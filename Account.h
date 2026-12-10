#ifndef ACCOUNT_H_INCLUDED
#define ACCOUNT_H_INCLUDED
#endif // ACCOUNT_H_INCLUDED
#pragma once
#include <cstddef>
#include <deque>
#include <string>
#include "Transaction.h"

class Account {
public:
    static constexpr std::size_t kMaxStatementEntries = 5;

    Account(int userNumber, std::string accountNumber, long long balance);

    int userNumber() const;
    const std::string& accountNumber() const;
    const std::string& pin() const;
    bool hasPin() const;
    long long balance() const;
    const std::deque<Transaction>& statement() const;

    void setPin(std::string pin);
    void setStatement(std::deque<Transaction> entries);
    bool canDeposit(long long amount) const;
    bool deposit(long long amount);
    bool withdraw(long long amount);
    void addStatementEntry(const Transaction& entry);

private:
    int userNumber_;
    std::string accountNumber_;
    std::string pin_;
    bool hasPin_;
    long long balance_;
    std::deque<Transaction> statement_;
};
