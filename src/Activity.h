// Activity.h — one customer transaction or preference change
// (UML: ATM 1 -- 0..* Activity; logged through DB_Interface).
#pragma once

#include "Types.h"

#include <string>

namespace msb {

class Error_Handling;

class Activity {
public:
    Activity(int transaction_id, ActivityKind kind, Error_Handling* errors);

    // Transaction operations
    bool   amount(double value);                 // must be > 0
    void   withdrawal_account(AccountType account); // source account
    void   deposit_account(AccountType account);    // destination account
    double service_fee(UserType type);           // $3.50 for Non-MSB, else $0
    void   print(ReceiptType type) const;        // deliver a receipt line
    void   display_account() const;

    // ATM PREFERENCES operations
    void default_language(const std::string& language);
    bool fast_cash(int amount);                  // $10 increments only
    void default_account(AccountType account);
    void receipt(ReceiptType type);

    // Getters / setters
    int           get_transaction_id() const;
    ActivityKind  get_kind() const;
    double        get_amount() const;
    double        get_fee() const;
    AccountType   get_source() const;
    AccountType   get_destination() const;
    DepositMethod get_deposit_method() const;
    void          set_deposit_method(DepositMethod method);
    Preferences   get_preferences() const;
    std::string   summary() const;

private:
    int             transaction_id;
    ActivityKind    kind;
    double          amount_value       = 0.0;
    AccountType     account_type       = AccountType::Checking; // source
    AccountType     destination_type   = AccountType::Checking;
    DepositMethod   method             = DepositMethod::Cash;
    std::string     language           = "English";
    int             fast_cash_option   = 0;
    AccountType     default_account_id = AccountType::Checking;
    ReceiptType     receipt_type       = ReceiptType::Paper;
    double          service_fee_amount = kServiceFee;
    double          fee_applied        = 0.0;
    Error_Handling* errors;                       // association (1 -- 1)
};

} // namespace msb
