#include "Bank.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <utility>
using namespace std;
namespace {

// Tells whether the text is non-empty and made only of the digits 0-9.
bool allDigits(string_view text) {
    if (text.empty()) {
        return false;
    }
    return all_of(text.begin(), text.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
}

// Converts a time value to local calendar time in a way that is safe on every platform.
void toLocalTime(time_t value, tm& out) {
#ifdef _WIN32
    localtime_s(&out, &value);
#else
    localtime_r(&value, &out);
#endif
}

// Returns the absolute value of a signed amount as an unsigned number without overflow.
unsigned long long magnitude(long long value) {
    if (value < 0) {
        return 0ULL - static_cast<unsigned long long>(value);
    }
    return static_cast<unsigned long long>(value);
}

// Formats a number with comma thousands separators.
string groupDigits(unsigned long long value) {
    const string digits = to_string(value);
    string grouped;
    size_t count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(*it);
        ++count;
    }
    reverse(grouped.begin(), grouped.end());
    return grouped;
}

}

// Parses digit-only text into a number, returning nothing for bad input or overflow.
optional<long long> parseDigits(string_view text) {
    if (text.empty()) {
        return nullopt;
    }
    long long value = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            return nullopt;
        }
        const int digit = ch - '0';
        if (value > (numeric_limits<long long>::max() - digit) / 10) {
            return nullopt;
        }
        value = value * 10 + digit;
    }
    return value;
}

// Formats an amount as rands with comma separators, for example R1,250.
string formatMoney(long long amount) {
    return string(amount < 0 ? "-R" : "R") + groupDigits(magnitude(amount));
}

// Formats an amount as rands with an explicit sign, for example +R500 or -R500.
string formatSignedMoney(long long amount) {
    return string(amount < 0 ? "-R" : "+R") + groupDigits(magnitude(amount));
}

// Formats a date as DD Mon YYYY, for example 05 Nov 2026.
string formatDate(const Date& date) {
    static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int month = min(max(date.month, 1), 12);
    ostringstream out;
    out << setfill('0') << setw(2) << date.day << ' ' << kMonths[month - 1] << ' '
        << date.year;
    return out.str();
}

// Returns the local calendar date the given number of days before today.
Date dateDaysAgo(int days) {
    const time_t now = chrono::system_clock::to_time_t(chrono::system_clock::now());
    tm local{};
    toLocalTime(now, local);
    local.tm_mday -= days;
    local.tm_hour = 12;
    local.tm_min = 0;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    const time_t shifted = mktime(&local);
    tm result{};
    toLocalTime(shifted, result);
    return Date{result.tm_mday, result.tm_mon + 1, result.tm_year + 1900};
}

// Creates an empty bank seeded with a random number generator.
Bank::Bank() : rng_(random_device{}()), nextUserNumber_(1), sessionTransfers_(0) {}

// Tells whether the text is a valid 5 digit PIN.
bool Bank::isValidPin(string_view pin) {
    return pin.size() == kPinLength && allDigits(pin);
}

// Tells whether the text is a valid 10 digit account number.
bool Bank::isValidAccountNumber(string_view number) {
    return number.size() == kAccountNumberLength && allDigits(number);
}

// Finds, claims or creates the account for a PIN and starts a fresh card session.
optional<size_t> Bank::loginWithPin(string_view pin) {
    if (!isValidPin(pin)) {
        return nullopt;
    }
    sessionTransfers_ = 0;
    const string key(pin);
    const auto existing = byPin_.find(key);
    if (existing != byPin_.end()) {
        return existing->second;
    }
    if (!pending_.empty()) {
        const size_t index = pending_.front();
        pending_.pop_front();
        accounts_[index].setPin(key);
        byPin_[key] = index;
        return index;
    }
    return createAccountWithPin(key);
}

// Ends the card session and resets the per-session transfer counter.
void Bank::endSession() {
    sessionTransfers_ = 0;
}

// Returns the account stored at the given index.
const Account& Bank::account(size_t index) const {
    return accounts_.at(index);
}

// Validates a withdrawal amount against the rules and the account balance.
AmountCheck Bank::checkWithdrawal(size_t index, long long amount) const {
    if (amount <= 0) {
        return AmountCheck::NotPositive;
    }
    if (amount % 10 != 0) {
        return AmountCheck::NotRound;
    }
    if (amount > account(index).balance()) {
        return AmountCheck::Insufficient;
    }
    return AmountCheck::Ok;
}

// Validates a deposit amount against the rules and the deposit limit.
AmountCheck Bank::checkDeposit(long long amount) const {
    if (amount <= 0) {
        return AmountCheck::NotPositive;
    }
    if (amount > kMaxDeposit) {
        return AmountCheck::TooLarge;
    }
    if (amount % 10 != 0) {
        return AmountCheck::NotRound;
    }
    return AmountCheck::Ok;
}

// Validates a transfer amount against the sender's balance.
AmountCheck Bank::checkTransferAmount(size_t index, long long amount) const {
    if (amount <= 0) {
        return AmountCheck::NotPositive;
    }
    if (amount > account(index).balance()) {
        return AmountCheck::Insufficient;
    }
    if (amount > kMaxTransfer) {
        return AmountCheck::TooLarge;
    }
    return AmountCheck::Ok;
}

// Validates a recipient account number for the given sender.
RecipientCheck Bank::checkRecipient(size_t index, string_view number) const {
    if (!isValidAccountNumber(number)) {
        return RecipientCheck::BadFormat;
    }
    if (number == account(index).accountNumber()) {
        return RecipientCheck::OwnAccount;
    }
    return RecipientCheck::Ok;
}

// Withdraws money and records it as the newest statement entry.
bool Bank::withdraw(size_t index, long long amount) {
    if (checkWithdrawal(index, amount) != AmountCheck::Ok) {
        return false;
    }
    Account& target = accounts_[index];
    if (!target.withdraw(amount)) {
        return false;
    }
    target.addStatementEntry({-amount, dateDaysAgo(0)});
    return true;
}

// Deposits money and records it as the newest statement entry.
bool Bank::deposit(size_t index, long long amount) {
    if (checkDeposit(amount) != AmountCheck::Ok) {
        return false;
    }
    Account& target = accounts_[index];
    if (!target.deposit(amount)) {
        return false;
    }
    target.addStatementEntry({amount, dateDaysAgo(0)});
    return true;
}

// Tells whether the transfer limit for this card session has been reached.
bool Bank::transferLimitReached() const {
    return sessionTransfers_ >= kMaxSessionTransfers;
}

// Moves money to an existing or newly created pending account and updates both statements.
bool Bank::transfer(size_t from, string_view recipientNumber, long long amount) {
    if (transferLimitReached()) {
        return false;
    }
    if (checkRecipient(from, recipientNumber) != RecipientCheck::Ok) {
        return false;
    }
    if (checkTransferAmount(from, amount) != AmountCheck::Ok) {
        return false;
    }
    const auto found = byNumber_.find(string(recipientNumber));
    size_t to = 0;
    if (found != byNumber_.end()) {
        to = found->second;
        if (!accounts_[to].canDeposit(amount)) {
            return false;
        }
    } else {
        to = createPendingAccount(recipientNumber, amount);
    }
    applyTransfer(from, to, amount);
    ++sessionTransfers_;
    return true;
}

// Returns a random whole number between low and high inclusive.
long long Bank::randomInRange(long long low, long long high) {
    if (high < low) {
        return low;
    }
    uniform_int_distribution<long long> distribution(low, high);
    return distribution(rng_);
}

// Generates a random 10-digit account number that is not yet in use.
string Bank::uniqueAccountNumber() {
    while (true) {
        const string candidate =
            to_string(randomInRange(1000000000LL, 9999999999LL));
        if (byNumber_.find(candidate) == byNumber_.end()) {
            return candidate;
        }
    }
}

// Generates random past statement entries sorted newest first, never overdrawing the balance.
deque<Transaction> Bank::generateStatement(int count, long long balance) {
    vector<int> offsets;
    for (int i = 0; i < count; ++i) {
        offsets.push_back(static_cast<int>(randomInRange(1, 60)));
    }
    sort(offsets.begin(), offsets.end());
    deque<Transaction> entries;
    for (int offset : offsets) {
        long long amount = randomInRange(5, 200) * 10;
        if (randomInRange(0, 1) == 0) {
            amount = -amount;
        }
        if (amount < 0 && -amount > balance) {
            amount = -amount;
        }
        entries.push_back(Transaction{amount, dateDaysAgo(offset)});
    }
    return entries;
}

// Stores a new account with the next user number and indexes it by account number.
size_t Bank::registerAccount(const string& number, long long balance,
                                  deque<Transaction> statement) {
    const size_t index = accounts_.size();
    Account created(nextUserNumber_++, number, balance);
    created.setStatement(move(statement));
    accounts_.push_back(move(created));
    byNumber_[number] = index;
    return index;
}

// Creates a brand new account for a PIN with a random balance and statement.
size_t Bank::createAccountWithPin(const string& pin) {
    const long long balance = randomInRange(1000, 50000);
    const size_t index =
        registerAccount(uniqueAccountNumber(), balance, generateStatement(5, balance));
    accounts_[index].setPin(pin);
    byPin_[pin] = index;
    return index;
}

// Creates a pending account without a PIN that is ready to receive the given transfer.
size_t Bank::createPendingAccount(string_view number, long long amount) {
    const long long upper = max(1000LL, 50000LL - amount);
    const long long base = randomInRange(1000, upper);
    const size_t index =
        registerAccount(string(number), base, generateStatement(4, base + amount));
    pending_.push_back(index);
    return index;
}

// Debits the sender, credits the recipient and records both statement entries.
void Bank::applyTransfer(size_t from, size_t to, long long amount) {
    const Date today = dateDaysAgo(0);
    accounts_[from].withdraw(amount);
    accounts_[from].addStatementEntry({-amount, today});
    accounts_[to].deposit(amount);
    accounts_[to].addStatementEntry({amount, today});
}
