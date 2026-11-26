#include "Types.h"

#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace msb {

std::string to_string(UserType t) {
    switch (t) {
        case UserType::NonMSB:       return "Non-MSB";
        case UserType::MSB:          return "MSB";
        case UserType::MSBPreferred: return "MSB Preferred";
        case UserType::Unknown:      break;
    }
    return "Unknown";
}

std::string to_string(AccountType t) {
    switch (t) {
        case AccountType::Checking:     return "Checking";
        case AccountType::Savings:      return "Savings";
        case AccountType::MoneyMarket:  return "Money Market";
        case AccountType::CD:           return "Certificate of Deposit";
        case AccountType::Mortgage:     return "Mortgage";
        case AccountType::ConsumerLoan: return "Consumer Loan";
    }
    return "Unknown";
}

std::string to_string(ActivityKind k) {
    switch (k) {
        case ActivityKind::Withdrawal:     return "Withdrawal";
        case ActivityKind::Deposit:        return "Deposit";
        case ActivityKind::Transfer:       return "Transfer";
        case ActivityKind::BalanceInquiry: return "Balance Inquiry";
        case ActivityKind::Preferences:    return "Preferences Update";
    }
    return "Unknown";
}

std::string to_string(DepositMethod m) {
    return m == DepositMethod::Cash ? "Cash" : "Check";
}

std::string to_string(ReceiptType r) {
    switch (r) {
        case ReceiptType::Paper: return "Paper";
        case ReceiptType::Email: return "Email";
        case ReceiptType::Text:  return "SMS";
        case ReceiptType::None:  return "No receipt";
    }
    return "Unknown";
}

std::string to_string(DiagnosticStep s) {
    switch (s) {
        case DiagnosticStep::Check:    return "check";
        case DiagnosticStep::Findings: return "findings";
        case DiagnosticStep::Test:     return "test";
        case DiagnosticStep::Fix:      return "fix";
        case DiagnosticStep::Report:   return "report";
    }
    return "unknown";
}

std::string format_money(double amount) {
    std::ostringstream os;
    os << (amount < 0 ? "-$" : "$") << std::fixed << std::setprecision(2) << std::fabs(amount);
    return os.str();
}

std::string mask_card(const std::string& card_number) {
    if (card_number.size() <= 4) return "****";
    return "****" + card_number.substr(card_number.size() - 4);
}

std::string now_timestamp() {
    const std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}

} // namespace msb
