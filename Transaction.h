#ifndef TRANSACTION_H_INCLUDED
#define TRANSACTION_H_INCLUDED

#pragma once

#endif // TRANSACTION_H_INCLUDED
struct Date {
    int day;
    int month;
    int year;
};

struct Transaction {
    long long amount;
    Date date;
};
