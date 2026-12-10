#include "Console.h"

#include <iostream>
using namespace std;
namespace {

struct InputClosed {};

constexpr int kMaxFailedAttempts = 4;
constexpr long long kPresets[4] = {50, 200, 500, 1000};

// Removes leading and trailing whitespace from the text.
string trim(const string& text) {
    const char* whitespace = " \t\r\n\f\v";
    const size_t first = text.find_first_not_of(whitespace);
    if (first == string::npos) {
        return string();
    }
    const size_t last = text.find_last_not_of(whitespace);
    return text.substr(first, last - first + 1);
}

// Tells whether the input asks to quit the program.
bool isQuit(const string& input) {
    return input == "q" || input == "Q";
}

// Builds the error message that explains why an amount was rejected.
string amountMessage(AmountCheck check, const string& tooLargeText) {
    switch (check) {
        case AmountCheck::NotPositive:
            return "The amount must be greater than zero.";
        case AmountCheck::NotRound:
            return "Please enter a round number (a multiple of 10, ending in 0).";
        case AmountCheck::TooLarge:
            return tooLargeText;
        case AmountCheck::Insufficient:
            return "Insufficient funds.";
        case AmountCheck::Ok:
            break;
    }
    return "Invalid amount.";
}

}

// Creates a console that drives the given bank.
Console::Console(Bank& bank) : bank_(bank), current_(0) {}

// Runs the ATM until the user quits at the PIN prompt or input ends.
void Console::run() {
    try {
        while (true) {
            waitForCard();
            const optional<size_t> login = promptPin();
            if (!login) {
                cout << "Goodbye.\n";
                return;
            }
            current_ = *login;
            runSession();
        }
    } catch (const InputClosed&) {
        cout << "\nInput closed. Goodbye.\n";
    }
}

// Prints a prompt and reads one trimmed line, stopping the program if input has ended.
string Console::prompt(string_view text) const {
    cout << text << flush;
    string line;
    if (!getline(cin, line)) {
        throw InputClosed{};
    }
    return trim(line);
}

// Prints the line that separates screens.
void Console::printDivider() const {
    cout << "\n----------------------------------------\n";
}

// Prints the main menu.
void Console::printMainMenu() const {
    printDivider();
    cout << "Main menu\n"
              << "1. View balance\n"
              << "2. Withdraw\n"
              << "3. Make deposit (max " << Bank::kMaxDeposit << ")\n"
              << "4. View statement\n"
              << "5. Transfer money\n"
              << "6. Remove card\n";
}

// Prints the withdraw or deposit options.
void Console::printAmountMenu(CashMode mode) const {
    cout << (mode == CashMode::Withdraw ? "Withdraw\n" : "Make deposit\n");
    for (int i = 0; i < 4; ++i) {
        cout << (i + 1) << ". " << kPresets[i] << "\n";
    }
    cout << "5. Own amount\n"
              << "0. Back\n";
}

// Keeps asking until the user enters 0 to go back.
void Console::waitForBack() {
    cout << "0. Back\n";
    while (prompt("Select option: ") != "0") {
        cout << "Invalid option. Enter 0 to go back.\n";
    }
}

// Shows the start screen and waits for the card to be inserted.
void Console::waitForCard() {
    printDivider();
    cout << "Welcome to Bhele Bank\n";
    cout << "Press \"k\" to insert card\n";
    while (true) {
        const string input = prompt("> ");
        if (input == "k" || input == "K") {
            return;
        }
        cout << "Invalid input. Press \"k\" to insert card.\n";
    }
}

// Asks for a PIN until it is valid, returning nothing if the user chooses to quit.
optional<size_t> Console::promptPin() {
    printDivider();
    while (true) {
        const string input = prompt("Enter your 5 digit PIN (q to quit): ");
        if (isQuit(input)) {
            return nullopt;
        }
        const optional<size_t> login = bank_.loginWithPin(input);
        if (login) {
            return login;
        }
        cout << "Invalid PIN. Please enter exactly 5 digits.\n";
    }
}

// Greets the user and runs the main menu until the card is removed.
void Console::runSession() {
    printDivider();
    cout << "Welcome User " << bank_.account(current_).userNumber() << "\n";
    bool active = true;
    while (active) {
        printMainMenu();
        const string choice = prompt("Select option: ");
        if (choice == "1") {
            showBalance();
        } else if (choice == "2") {
            active = cashFlow(CashMode::Withdraw);
        } else if (choice == "3") {
            active = cashFlow(CashMode::Deposit);
        } else if (choice == "4") {
            showStatement();
        } else if (choice == "5") {
            active = transferFlow();
        } else if (choice == "6") {
            removeCard();
            active = false;
        } else {
            cout << "Invalid option. Please enter a number from 1 to 6.\n";
        }
    }
}

// Prints the card removal message and ends the card session.
void Console::removeCard() {
    cout << "Removing card...\n";
    bank_.endSession();
}

// Counts a failed attempt and removes the card when the limit is reached.
bool Console::tooManyFailures(int& failures) {
    ++failures;
    if (failures < kMaxFailedAttempts) {
        return false;
    }
    cout << "Too many failed attempts. Your card is being returned.\n";
    removeCard();
    return true;
}

// Shows the current balance.
void Console::showBalance() {
    printDivider();
    cout << "Balance: " << formatMoney(bank_.account(current_).balance()) << "\n";
    waitForBack();
}

// Shows the last five transactions, newest first, and the balance.
void Console::showStatement() {
    printDivider();
    const Account& current = bank_.account(current_);
    cout << "Statement\n";
    for (const Transaction& entry : current.statement()) {
        cout << formatDate(entry.date) << "    " << formatSignedMoney(entry.amount) << "\n";
    }
    cout << "Balance: " << formatMoney(current.balance()) << "\n";
    waitForBack();
}

// Runs the withdraw or deposit screen, returning false if the card was removed.
bool Console::cashFlow(CashMode mode) {
    int failures = 0;
    while (true) {
        printDivider();
        printAmountMenu(mode);
        const string choice = prompt("Select option: ");
        const AmountEntry entry = readAmountEntry(choice);
        if (entry.kind == EntryKind::Back) {
            return true;
        }
        if (entry.kind == EntryKind::BadChoice) {
            cout << "Invalid option. Please choose 0 to 5.\n";
            continue;
        }
        if (entry.kind == EntryKind::Amount && tryCash(mode, entry.value)) {
            return true;
        }
        if (tooManyFailures(failures)) {
            return false;
        }
    }
}

// Turns a menu choice into a preset amount, a typed amount, or a navigation result.
Console::AmountEntry Console::readAmountEntry(const string& choice) {
    if (choice == "0") {
        return {EntryKind::Back, 0};
    }
    if (choice.size() == 1 && choice[0] >= '1' && choice[0] <= '4') {
        return {EntryKind::Amount, kPresets[choice[0] - '1']};
    }
    if (choice == "5") {
        return readOwnAmount();
    }
    return {EntryKind::BadChoice, 0};
}

// Asks the user to type an amount.
Console::AmountEntry Console::readOwnAmount() {
    const string input = prompt("Enter amount (0 to go back): ");
    if (input == "0") {
        return {EntryKind::Back, 0};
    }
    const optional<long long> value = parseDigits(input);
    if (!value) {
        cout << "Invalid amount. Please enter a whole number using digits only.\n";
        return {EntryKind::BadAmount, 0};
    }
    return {EntryKind::Amount, *value};
}

// Validates and performs a withdrawal or deposit, printing the result.
bool Console::tryCash(CashMode mode, long long amount) {
    const bool withdrawing = mode == CashMode::Withdraw;
    const AmountCheck check =
        withdrawing ? bank_.checkWithdrawal(current_, amount) : bank_.checkDeposit(amount);
    if (check != AmountCheck::Ok) {
        const string limit = "Deposits are limited to " + formatMoney(Bank::kMaxDeposit) + ".";
        cout << amountMessage(check, limit) << "\n";
        return false;
    }
    const bool done =
        withdrawing ? bank_.withdraw(current_, amount) : bank_.deposit(current_, amount);
    if (!done) {
        cout << "The transaction could not be completed.\n";
        return false;
    }
    if (withdrawing) {
        cout << "Withdrawing " << formatMoney(amount) << "\n";
    } else {
        cout << formatSignedMoney(amount) << " deposited\n";
    }
    cout << "New balance: " << formatMoney(bank_.account(current_).balance()) << "\n";
    return true;
}

// Runs the transfer screen, returning false if the card was removed.
bool Console::transferFlow() {
    printDivider();
    if (bank_.transferLimitReached()) {
        cout << "Transfer limit reached. Only " << Bank::kMaxSessionTransfers
                  << " transfers are allowed per card session.\n";
        return true;
    }
    string recipient;
    if (!promptRecipient(recipient)) {
        return true;
    }
    return promptTransferAmount(recipient);
}

// Asks for a valid recipient account number, returning false if the user goes back.
bool Console::promptRecipient(string& recipient) {
    while (true) {
        const string input =
            prompt("Enter 10 digit recipient account number (0 to go back): ");
        if (input == "0") {
            return false;
        }
        const RecipientCheck check = bank_.checkRecipient(current_, input);
        if (check == RecipientCheck::Ok) {
            recipient = input;
            return true;
        }
        if (check == RecipientCheck::BadFormat) {
            cout << "Invalid account number. It must be exactly 10 digits, numbers only.\n";
        } else {
            cout << "You cannot transfer money to your own account.\n";
        }
    }
}

// Asks for the transfer amount, returning false if the card was removed.
bool Console::promptTransferAmount(const string& recipient) {
    int failures = 0;
    while (true) {
        const string input = prompt("Enter amount to transfer (0 to go back): ");
        if (input == "0") {
            return true;
        }
        if (attemptTransfer(recipient, input)) {
            return true;
        }
        if (tooManyFailures(failures)) {
            return false;
        }
    }
}

// Validates and performs one transfer attempt, returning true if it succeeded.
bool Console::attemptTransfer(const string& recipient, const string& input) {
    const optional<long long> amount = parseDigits(input);
    if (!amount) {
        cout << "Invalid amount. Please enter a whole number using digits only.\n";
        return false;
    }
    const AmountCheck check = bank_.checkTransferAmount(current_, *amount);
    if (check != AmountCheck::Ok) {
        cout << amountMessage(check, "That amount is too large to transfer.") << "\n";
        return false;
    }
    if (!bank_.transfer(current_, recipient, *amount)) {
        cout << "The transfer could not be completed.\n";
        return false;
    }
    cout << "Transferring " << formatMoney(*amount) << "\n";
    cout << "New balance: " << formatMoney(bank_.account(current_).balance()) << "\n";
    return true;
}
