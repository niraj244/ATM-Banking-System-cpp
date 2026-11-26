// Types.h — shared enumerations, business-rule constants and helpers
// for the Montana Savings Bank (MSB) ATM system.
#pragma once

#include <string>

namespace msb {

enum class UserType { Unknown, NonMSB, MSB, MSBPreferred };

enum class AccountType { Checking, Savings, MoneyMarket, CD, Mortgage, ConsumerLoan };

enum class ActivityKind { Withdrawal, Deposit, Transfer, BalanceInquiry, Preferences };

enum class DepositMethod { Cash, Check };

enum class ReceiptType { Paper, Email, Text, None };

enum class DiagnosticStep { Check, Findings, Test, Fix, Report };

// ---- Business rules (from the MSB requirements specification) ----
constexpr double kServiceFee              = 3.50;   // charged to Non-MSB customers
constexpr double kDailyWithdrawalLimit    = 500.00; // per card, per day
constexpr double kPreferredOverdraftLimit = 500.00; // overdraft protection ceiling
constexpr int    kMaxPinAttempts          = 3;      // card locks on the 3rd bad PIN
constexpr int    kMaxLoginAttempts        = 3;      // staff lockout threshold
constexpr int    kCheckHoldDays           = 3;      // MSB / Non-MSB check hold
constexpr int    kOtpLifetimeMinutes      = 5;      // MFA one-time passcode lifetime

inline bool is_loan(AccountType t) {
    return t == AccountType::Mortgage || t == AccountType::ConsumerLoan;
}

// Customer-facing preferences (ATM PREFERENCES use case).
struct Preferences {
    std::string language        = "English";
    int         fast_cash_amount = 0; // 0 = not configured
    AccountType default_account  = AccountType::Checking;
    ReceiptType receipt          = ReceiptType::Paper;
};

std::string to_string(UserType t);
std::string to_string(AccountType t);
std::string to_string(ActivityKind k);
std::string to_string(DepositMethod m);
std::string to_string(ReceiptType r);
std::string to_string(DiagnosticStep s);

std::string format_money(double amount);
std::string mask_card(const std::string& card_number);
std::string now_timestamp();

} // namespace msb
