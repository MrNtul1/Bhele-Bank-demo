#ifndef CONSOLE_H_INCLUDED
#define CONSOLE_H_INCLUDED
#endif // CONSOLE_H_INCLUDED

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "Bank.h"

class Console {
public:
    explicit Console(Bank& bank);

    void run();

private:
    enum class CashMode { Withdraw, Deposit };
    enum class EntryKind { Back, BadChoice, BadAmount, Amount };

    struct AmountEntry {
        EntryKind kind;
        long long value;
    };

    Bank& bank_;
    std::size_t current_;

    std::string prompt(std::string_view text) const;
    void printDivider() const;
    void printMainMenu() const;
    void printAmountMenu(CashMode mode) const;
    void waitForBack();
    void waitForCard();
    std::optional<std::size_t> promptPin();
    void runSession();
    void removeCard();
    bool tooManyFailures(int& failures);
    void showBalance();
    void showStatement();
    bool cashFlow(CashMode mode);
    AmountEntry readAmountEntry(const std::string& choice);
    AmountEntry readOwnAmount();
    bool tryCash(CashMode mode, long long amount);
    bool transferFlow();
    bool promptRecipient(std::string& recipient);
    bool promptTransferAmount(const std::string& recipient);
    bool attemptTransfer(const std::string& recipient, const std::string& input);
};
