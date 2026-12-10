#include "Bank.h"
#include "Console.h"

// Creates the bank and console and runs the ATM simulation.
int main() {
    Bank bank;
    Console console(bank);


    console.run();
    return 0;
}
