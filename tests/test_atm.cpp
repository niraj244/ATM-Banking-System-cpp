// Integration tests for customer sessions through the ATM controller:
// authentication, withdrawals, deposits, transfers and preferences.

#include "ATM.h"
#include "DB_Interface.h"
#include "Error_Handling.h"
#include "MFA.h"
#include "test_framework.h"

using namespace msb;

namespace {

const std::string kPreferredCard = "1000000000000001"; // PIN 1111
const std::string kMsbCard       = "2000000000000002"; // PIN 2222
const std::string kNonMsbCard    = "3000000000000003"; // PIN 3333

// A fully wired ATM with three seeded customers, one per tier.
struct Bank {
    DB_Interface   db;
    Error_Handling errors;
    MFA            mfa;
    ATM            atm;

    explicit Bank(double cash = 10000.0) : atm(42, "Test Branch", "SERVICE-KEY", cash, &db, &mfa, &errors) {
        CustomerRecord preferred;
        preferred.pin      = "1111";
        preferred.type     = UserType::MSBPreferred;
        preferred.accounts = {{AccountType::Checking, 100.0},    {AccountType::Savings, 1000.0},
                              {AccountType::MoneyMarket, 500.0}, {AccountType::Mortgage, 2000.0},
                              {AccountType::ConsumerLoan, 300.0}};
        db.register_card(kPreferredCard, preferred);

        CustomerRecord msb;
        msb.pin      = "2222";
        msb.type     = UserType::MSB;
        msb.accounts = {{AccountType::Checking, 400.0}, {AccountType::Savings, 200.0}};
        db.register_card(kMsbCard, msb);

        CustomerRecord non_msb;
        non_msb.pin      = "3333";
        non_msb.type     = UserType::NonMSB;
        non_msb.accounts = {{AccountType::Checking, 300.0}, {AccountType::Savings, 100.0},
                            {AccountType::MoneyMarket, 50.0}};
        db.register_card(kNonMsbCard, non_msb);
    }
};

} // namespace

// ---------------- Authentication ----------------

TEST_CASE(each_tier_can_log_in) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.db.user_type() == UserType::MSBPreferred);
    b.atm.end_session(ReceiptType::None);

    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(b.db.user_type() == UserType::MSB);
    b.atm.end_session(ReceiptType::None);

    CHECK(b.atm.insert_card(kNonMsbCard, "3333"));
    CHECK(b.db.user_type() == UserType::NonMSB);
}

TEST_CASE(three_invalid_pins_lock_the_card) {
    Bank b;
    CHECK(!b.atm.insert_card(kMsbCard, "0000"));
    CHECK(!b.atm.insert_card(kMsbCard, "0001"));
    CHECK(b.errors.get_retry_count() == 2);
    CHECK(!b.atm.insert_card(kMsbCard, "0002"));
    CHECK(b.errors.get_is_locked());
    CHECK(!b.atm.insert_card(kMsbCard, "2222")); // correct PIN no longer works
    CHECK(b.errors.get_error_code() == 301);     // "call the bank"
}

TEST_CASE(transactions_require_an_active_session) {
    Bank b;
    CHECK(!b.atm.withdraw(AccountType::Checking, 20));
    CHECK(b.errors.get_error_code() == 403);
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    b.atm.end_session(ReceiptType::Paper);
    CHECK(!b.atm.isSessionActive());
    CHECK(!b.atm.deposit(AccountType::Checking, 20, DepositMethod::Cash));
}

// ---------------- Withdrawal ----------------

TEST_CASE(withdrawal_debits_account_and_cash_stack) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(b.atm.withdraw(AccountType::Checking, 100));
    CHECK_MONEY(b.db.balance(AccountType::Checking), 300.0);
    CHECK_MONEY(b.atm.inventory(), 9900.0);
}

TEST_CASE(withdrawal_must_be_a_10_dollar_increment) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.withdraw(AccountType::Checking, 45));
    CHECK(b.errors.get_error_code() == 100);
    CHECK_MONEY(b.db.balance(AccountType::Checking), 400.0);
}

TEST_CASE(daily_limit_of_500_spans_transactions) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.withdraw(AccountType::Savings, 300));
    CHECK(!b.atm.withdraw(AccountType::Savings, 210));
    CHECK(b.atm.withdraw(AccountType::Savings, 200));
    CHECK(!b.atm.withdraw(AccountType::Savings, 10));
    CHECK_MONEY(b.db.withdrawn_today(), 500.0);
}

TEST_CASE(daily_limit_persists_across_sessions) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(b.atm.withdraw(AccountType::Checking, 300));
    b.atm.end_session(ReceiptType::None);
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.withdraw(AccountType::Savings, 210));
    CHECK(b.atm.withdraw(AccountType::Savings, 150));
}

TEST_CASE(msb_customer_cannot_overdraw) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.withdraw(AccountType::Checking, 410));
    CHECK(b.errors.get_error_code() == 101);
}

TEST_CASE(preferred_customer_gets_overdraft_protection) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.withdraw(AccountType::Checking, 500)); // $100 balance -> -$400
    CHECK_MONEY(b.db.balance(AccountType::Checking), -400.0);
}

TEST_CASE(preferred_overdraft_is_capped_at_500) {
    Bank b;
    CustomerRecord overdrawn;
    overdrawn.pin      = "1111";
    overdrawn.type     = UserType::MSBPreferred;
    overdrawn.accounts = {{AccountType::Checking, -100.0}};
    b.db.register_card(kPreferredCard, overdrawn);

    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(!b.atm.withdraw(AccountType::Checking, 410)); // would reach -$510
    CHECK(b.atm.withdraw(AccountType::Checking, 400));  // exactly -$500
    CHECK_MONEY(b.db.balance(AccountType::Checking), -500.0);
}

TEST_CASE(preferred_can_draw_on_consumer_loan) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.withdraw(AccountType::ConsumerLoan, 40));
    CHECK_MONEY(b.db.balance(AccountType::ConsumerLoan), 340.0); // amount owed grows
}

TEST_CASE(non_msb_pays_fee_and_is_limited_to_checking_and_savings) {
    Bank b;
    CHECK(b.atm.insert_card(kNonMsbCard, "3333"));
    CHECK(b.atm.withdraw(AccountType::Checking, 100));
    CHECK_MONEY(b.db.balance(AccountType::Checking), 196.50);
    CHECK(!b.atm.withdraw(AccountType::MoneyMarket, 20));
    CHECK(b.errors.get_error_code() == 403);
}

TEST_CASE(atm_cannot_dispense_more_than_cash_on_hand) {
    Bank b(50.0);
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(!b.atm.withdraw(AccountType::Savings, 100));
    CHECK(b.atm.withdraw(AccountType::Savings, 50));
    CHECK_MONEY(b.atm.inventory(), 0.0);
}

// ---------------- Deposit ----------------

TEST_CASE(cash_deposit_rejects_coins) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.deposit(AccountType::Savings, 20.75, DepositMethod::Cash));
    CHECK(b.errors.get_error_code() == 100);
    CHECK(b.atm.deposit(AccountType::Savings, 20, DepositMethod::Cash));
    CHECK_MONEY(b.db.balance(AccountType::Savings), 220.0);
}

TEST_CASE(check_deposit_has_no_upper_limit) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.deposit(AccountType::MoneyMarket, 100000.55, DepositMethod::Check));
    CHECK_MONEY(b.db.balance(AccountType::MoneyMarket), 100500.55);
}

TEST_CASE(non_msb_deposit_is_charged_fee) {
    Bank b;
    CHECK(b.atm.insert_card(kNonMsbCard, "3333"));
    CHECK(b.atm.deposit(AccountType::Savings, 60, DepositMethod::Cash));
    CHECK_MONEY(b.db.balance(AccountType::Savings), 156.50);
    CHECK(!b.atm.deposit(AccountType::MoneyMarket, 60, DepositMethod::Cash));
}

// ---------------- Transfer ----------------

TEST_CASE(non_msb_cannot_transfer) {
    Bank b;
    CHECK(b.atm.insert_card(kNonMsbCard, "3333"));
    CHECK(!b.atm.transfer(AccountType::Checking, AccountType::Savings, 50));
    CHECK(b.errors.get_error_code() == 403);
}

TEST_CASE(transfer_moves_money_between_accounts) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(b.atm.transfer(AccountType::Savings, AccountType::Checking, 50));
    CHECK_MONEY(b.db.balance(AccountType::Savings), 150.0);
    CHECK_MONEY(b.db.balance(AccountType::Checking), 450.0);
}

TEST_CASE(transfer_rejects_insufficient_funds_and_zeroing_out) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.transfer(AccountType::Savings, AccountType::Checking, 250));
    CHECK(b.errors.get_error_code() == 101);
    CHECK(!b.atm.transfer(AccountType::Savings, AccountType::Checking, 200));
    CHECK(b.errors.get_error_code() == 102);
    CHECK_MONEY(b.db.balance(AccountType::Savings), 200.0);
}

TEST_CASE(transfer_to_loan_reduces_amount_owed) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.transfer(AccountType::Savings, AccountType::Mortgage, 500));
    CHECK_MONEY(b.db.balance(AccountType::Savings), 500.0);
    CHECK_MONEY(b.db.balance(AccountType::Mortgage), 1500.0);
}

TEST_CASE(transfer_cannot_overpay_a_loan) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(!b.atm.transfer(AccountType::MoneyMarket, AccountType::ConsumerLoan, 400)); // owes $300
    CHECK(b.errors.get_error_code() == 100);
}

TEST_CASE(transfer_cannot_originate_from_a_loan) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(!b.atm.transfer(AccountType::Mortgage, AccountType::Checking, 100));
    CHECK(!b.atm.transfer(AccountType::Checking, AccountType::Checking, 10));
}

// ---------------- Preferences ----------------

TEST_CASE(preferences_are_saved_and_fast_cash_uses_them) {
    Bank b;
    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.atm.set_preferences({"Spanish", 60, AccountType::Savings, ReceiptType::Email}));
    b.atm.end_session(ReceiptType::None);

    CHECK(b.atm.insert_card(kPreferredCard, "1111"));
    CHECK(b.db.preferences().language == "Spanish");
    CHECK(b.atm.withdraw_fast_cash());
    CHECK_MONEY(b.db.balance(AccountType::Savings), 940.0);
}

TEST_CASE(preferences_reject_invalid_fast_cash_and_non_msb) {
    Bank b;
    CHECK(b.atm.insert_card(kMsbCard, "2222"));
    CHECK(!b.atm.set_preferences({"English", 55, AccountType::Checking, ReceiptType::Paper}));
    CHECK(!b.atm.withdraw_fast_cash()); // nothing saved yet
    b.atm.end_session(ReceiptType::None);

    CHECK(b.atm.insert_card(kNonMsbCard, "3333"));
    CHECK(!b.atm.set_preferences({"English", 50, AccountType::Checking, ReceiptType::Paper}));
    CHECK(b.errors.get_error_code() == 403);
}
