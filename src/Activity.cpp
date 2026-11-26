#include "Activity.h"

#include "Error_Handling.h"

#include <iostream>

namespace msb {

Activity::Activity(int transaction_id, ActivityKind kind, Error_Handling* errors)
    : transaction_id(transaction_id), kind(kind), errors(errors) {}

bool Activity::amount(double value) {
    if (value <= 0.0) {
        errors->invalid_amount("amount must be greater than $0.00");
        return false;
    }
    amount_value = value;
    return true;
}

void Activity::withdrawal_account(AccountType account) { account_type = account; }
void Activity::deposit_account(AccountType account) { destination_type = account; }

double Activity::service_fee(UserType type) {
    fee_applied = (type == UserType::NonMSB) ? service_fee_amount : 0.0;
    return fee_applied;
}

void Activity::print(ReceiptType type) const {
    if (type == ReceiptType::None) return;
    std::cout << "  (" << to_string(type) << " receipt) " << summary() << '\n';
}

void Activity::display_account() const {
    std::cout << "  Selected account: " << to_string(account_type) << '\n';
}

void Activity::default_language(const std::string& lang) { language = lang; }

bool Activity::fast_cash(int value) {
    if (value <= 0 || value % 10 != 0 || value > static_cast<int>(kDailyWithdrawalLimit)) {
        errors->invalid_amount("Fast Cash must be a $10 increment between $10 and $500");
        return false;
    }
    fast_cash_option = value;
    return true;
}

void Activity::default_account(AccountType account) { default_account_id = account; }
void Activity::receipt(ReceiptType type) { receipt_type = type; }

int Activity::get_transaction_id() const { return transaction_id; }
ActivityKind Activity::get_kind() const { return kind; }
double Activity::get_amount() const { return amount_value; }
double Activity::get_fee() const { return fee_applied; }
AccountType Activity::get_source() const { return account_type; }
AccountType Activity::get_destination() const { return destination_type; }
DepositMethod Activity::get_deposit_method() const { return method; }
void Activity::set_deposit_method(DepositMethod m) { method = m; }

Preferences Activity::get_preferences() const {
    return Preferences{language, fast_cash_option, default_account_id, receipt_type};
}

std::string Activity::summary() const {
    std::string s = "#" + std::to_string(transaction_id) + " " + to_string(kind);
    switch (kind) {
        case ActivityKind::Withdrawal:
            s += " " + format_money(amount_value) + " from " + to_string(account_type);
            break;
        case ActivityKind::Deposit:
            s += " " + format_money(amount_value) + " (" + to_string(method) + ") to " +
                 to_string(destination_type);
            break;
        case ActivityKind::Transfer:
            s += " " + format_money(amount_value) + " from " + to_string(account_type) + " to " +
                 to_string(destination_type);
            break;
        case ActivityKind::BalanceInquiry:
            s += " on " + to_string(account_type);
            break;
        case ActivityKind::Preferences:
            s += " (language=" + language + ", fast cash=" + format_money(fast_cash_option) +
                 ", receipt=" + to_string(receipt_type) + ")";
            break;
    }
    if (fee_applied > 0.0) s += " | fee " + format_money(fee_applied);
    return s;
}

} // namespace msb
