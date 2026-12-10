#ifndef BANK_H_INCLUDED
#define BANK_H_INCLUDED



#endif // BANK_H_INCLUDED
#pragma once

#include <cstddef>
#include <deque>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Account.h"
#include "Transaction.h"



enum class AmountCheck { Ok, NotPositive, NotRound, TooLarge, Insufficient };

enum class RecipientCheck { Ok, BadFormat, OwnAccount };

std::optional<long long> parseDigits(std::string_view text);
std::string formatMoney(long long amount);
std::string formatSignedMoney(long long amount);
std::string formatDate(const Date& date);
Date dateDaysAgo(int days);

class Bank {
public:
    static constexpr long long kMaxDeposit = 5000;
    static constexpr long long kMaxTransfer = std::numeric_limits<long long>::max() / 4;
    static constexpr int kMaxSessionTransfers = 2;
    static constexpr std::size_t kPinLength = 5;
    static constexpr std::size_t kAccountNumberLength = 10;

    Bank();

    static bool isValidPin(std::string_view pin);
    static bool isValidAccountNumber(std::string_view number);

    std::optional<std::size_t> loginWithPin(std::string_view pin);
    void endSession();
    const Account& account(std::size_t index) const;

    AmountCheck checkWithdrawal(std::size_t index, long long amount) const;
    AmountCheck checkDeposit(long long amount) const;
    AmountCheck checkTransferAmount(std::size_t index, long long amount) const;
    RecipientCheck checkRecipient(std::size_t index, std::string_view number) const;

    bool withdraw(std::size_t index, long long amount);
    bool deposit(std::size_t index, long long amount);
    bool transferLimitReached() const;
    bool transfer(std::size_t from, std::string_view recipientNumber, long long amount);

private:
    std::vector<Account> accounts_;
    std::unordered_map<std::string, std::size_t> byPin_;
    std::unordered_map<std::string, std::size_t> byNumber_;
    std::deque<std::size_t> pending_;
    std::mt19937 rng_;
    int nextUserNumber_;
    int sessionTransfers_;

    long long randomInRange(long long low, long long high);
    std::string uniqueAccountNumber();
    std::deque<Transaction> generateStatement(int count, long long balance);
    std::size_t registerAccount(const std::string& number, long long balance,
                                std::deque<Transaction> statement);
    std::size_t createAccountWithPin(const std::string& pin);
    std::size_t createPendingAccount(std::string_view number, long long amount);
    void applyTransfer(std::size_t from, std::size_t to, long long amount);
};
