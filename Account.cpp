#include "Account.h"

#include <limits>
#include <utility>
using namespace std;
// Creates an account with the given identifiers and a non-negative starting balance.
Account::Account(int userNumber, string accountNumber, long long balance)
    : userNumber_(userNumber),
      accountNumber_(move(accountNumber)),
      hasPin_(false),
      balance_(balance < 0 ? 0 : balance) {}

// Returns the sequential user number of this account.
int Account::userNumber() const {
    return userNumber_;
}

// Returns the 10-digit account number.
const string& Account::accountNumber() const {
    return accountNumber_;
}

// Returns the PIN, which is empty until one has been assigned.
const string& Account::pin() const {
    return pin_;
}

// Tells whether a PIN has been assigned to this account.
bool Account::hasPin() const {
    return hasPin_;
}

// Returns the current balance in whole rands.
long long Account::balance() const {
    return balance_;
}

// Returns the statement entries, newest first.
const deque<Transaction>& Account::statement() const {
    return statement_;
}

// Assigns the PIN to this account.
void Account::setPin(string pin) {
    pin_ = move(pin);
    hasPin_ = true;
}

// Replaces the statement with the given entries, keeping only the newest five.
void Account::setStatement(deque<Transaction> entries) {
    statement_ = move(entries);
    while (statement_.size() > kMaxStatementEntries) {
        statement_.pop_back();
    }
}

// Tells whether the amount can be added without overflowing the balance.
bool Account::canDeposit(long long amount) const {
    return amount > 0 && balance_ <= numeric_limits<long long>::max() - amount;
}

// Adds the amount to the balance and reports whether it was accepted.
bool Account::deposit(long long amount) {
    if (!canDeposit(amount)) {
        return false;
    }
    balance_ += amount;
    return true;
}

// Removes the amount from the balance unless that would make it negative.
bool Account::withdraw(long long amount) {
    if (amount <= 0 || amount > balance_) {
        return false;
    }
    balance_ -= amount;
    return true;
}

// Adds an entry as the newest statement item and drops the oldest beyond five.
void Account::addStatementEntry(const Transaction& entry) {
    statement_.push_front(entry);
    while (statement_.size() > kMaxStatementEntries) {
        statement_.pop_back();
    }
}
