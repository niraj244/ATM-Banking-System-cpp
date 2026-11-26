// Unit tests for the building-block classes: Types, Screen, Error_Handling,
// Activity, MFA and DB_Interface.

#include "Activity.h"
#include "DB_Interface.h"
#include "Error_Handling.h"
#include "MFA.h"
#include "Screen.h"
#include "Types.h"
#include "test_framework.h"

#include <cctype>

using namespace msb;

// ---------------- Types ----------------

TEST_CASE(format_money_formats_sign_and_cents) {
    CHECK(format_money(3.5) == "$3.50");
    CHECK(format_money(0) == "$0.00");
    CHECK(format_money(-150) == "-$150.00");
    CHECK(format_money(179000) == "$179000.00");
}

TEST_CASE(mask_card_reveals_only_last_four_digits) {
    CHECK(mask_card("4000123412341111") == "****1111");
    CHECK(mask_card("12") == "****");
}

TEST_CASE(loan_accounts_are_identified) {
    CHECK(is_loan(AccountType::Mortgage));
    CHECK(is_loan(AccountType::ConsumerLoan));
    CHECK(!is_loan(AccountType::Checking));
    CHECK(!is_loan(AccountType::CD));
}

// ---------------- Screen ----------------

TEST_CASE(screen_brightness_is_clamped_to_0_100) {
    Screen s;
    s.set_brightness(150);
    CHECK(s.get_brightness() == 100);
    s.set_brightness(-5);
    CHECK(s.get_brightness() == 0);
    s.set_brightness(42);
    CHECK(s.get_brightness() == 42);
}

TEST_CASE(screen_keeps_exactly_one_active_screen) {
    Screen s;
    s.display_main_menu(UserType::MSB);
    CHECK(s.get_active_screen() == "MAIN MENU");
    s.display_view_menu();
    CHECK(s.get_active_screen() == "BALANCE");
    CHECK(s.get_screen_id() == 2);
}

// ---------------- Error_Handling ----------------

TEST_CASE(retry_count_is_clamped_to_0_3) {
    Error_Handling e;
    e.set_retry_count(10);
    CHECK(e.get_retry_count() == 3);
    e.set_retry_count(-1);
    CHECK(e.get_retry_count() == 0);
}

TEST_CASE(invalid_mfa_triggers_lock) {
    Error_Handling e;
    e.invalid_MFA();
    CHECK(e.get_is_locked());
    CHECK(e.get_error_code() == 300);
    e.reset();
    CHECK(!e.get_is_locked());
    CHECK(e.get_error_code() == 0);
}

// ---------------- Activity ----------------

TEST_CASE(activity_rejects_non_positive_amounts) {
    Error_Handling e;
    Activity a(1, ActivityKind::Withdrawal, &e);
    CHECK(!a.amount(0));
    CHECK(!a.amount(-20));
    CHECK(e.get_error_code() == 100);
    CHECK(a.amount(20));
    CHECK_MONEY(a.get_amount(), 20.0);
}

TEST_CASE(service_fee_applies_only_to_non_msb) {
    Error_Handling e;
    Activity a(1, ActivityKind::Withdrawal, &e);
    CHECK_MONEY(a.service_fee(UserType::NonMSB), 3.50);
    CHECK_MONEY(a.service_fee(UserType::MSB), 0.0);
    CHECK_MONEY(a.service_fee(UserType::MSBPreferred), 0.0);
}

TEST_CASE(fast_cash_requires_10_dollar_increments_up_to_500) {
    Error_Handling e;
    Activity a(1, ActivityKind::Preferences, &e);
    CHECK(!a.fast_cash(105));
    CHECK(!a.fast_cash(0));
    CHECK(!a.fast_cash(510));
    CHECK(a.fast_cash(250));
    CHECK(a.get_preferences().fast_cash_amount == 250);
}

// ---------------- MFA ----------------

TEST_CASE(mfa_code_is_six_digits) {
    MFA m;
    const std::string code = m.issue_otp("alice");
    CHECK(code.size() == 6);
    for (char c : code) CHECK(std::isdigit(static_cast<unsigned char>(c)));
    CHECK(m.get_is_valid());
}

TEST_CASE(mfa_code_is_single_use) {
    MFA m;
    const std::string code = m.issue_otp("alice");
    CHECK(m.authenticate("alice", code));
    CHECK(!m.authenticate("alice", code));
}

TEST_CASE(mfa_rejects_wrong_user_or_wrong_code) {
    MFA m;
    std::string code = m.issue_otp("alice");
    CHECK(!m.authenticate("bob", code));
    code = m.issue_otp("alice");
    CHECK(!m.authenticate("alice", "not-a-code"));
    CHECK(!m.get_is_valid()); // a failed attempt still consumes the code
}

// ---------------- DB_Interface ----------------

namespace {
DB_Interface make_db() {
    DB_Interface db;
    CustomerRecord r;
    r.pin      = "1234";
    r.type     = UserType::MSB;
    r.accounts = {{AccountType::Checking, 100.0}};
    db.register_card("1111222233334444", r);
    return db;
}
} // namespace

TEST_CASE(db_authenticate_reports_each_outcome) {
    DB_Interface db = make_db();
    CHECK(db.authenticate("0000000000000000", "1234") == AuthResult::UnknownCard);
    CHECK(db.authenticate("1111222233334444", "0000") == AuthResult::InvalidPin);
    CHECK(db.failed_attempts("1111222233334444") == 1);
    CHECK(db.authenticate("1111222233334444", "1234") == AuthResult::Success);
    CHECK(db.failed_attempts("1111222233334444") == 0); // reset on success
    CHECK(db.user_type() == UserType::MSB);
    CHECK(!db.get_session_ID().empty());

    db.cancel_session();
    CHECK(db.user_type() == UserType::Unknown);
    db.lock_card("1111222233334444");
    CHECK(db.authenticate("1111222233334444", "1234") == AuthResult::CardLocked);
}

TEST_CASE(db_requires_connection_before_processing) {
    DB_Interface db = make_db();
    Error_Handling e;
    CHECK(db.authenticate("1111222233334444", "1234") == AuthResult::Success);

    Activity deposit(1, ActivityKind::Deposit, &e);
    deposit.deposit_account(AccountType::Checking);
    deposit.amount(50);

    CHECK(!db.process_transaction(deposit)); // connection_status defaults to false
    CHECK(db.get_error_code() == 503);

    db.set_connection_status(true);
    CHECK(db.process_transaction(deposit));
    CHECK_MONEY(db.balance(AccountType::Checking), 150.0);
    CHECK(db.accounting_ledger().size() == 1);
}

TEST_CASE(db_rejects_transactions_without_a_session) {
    DB_Interface db = make_db();
    Error_Handling e;
    db.set_connection_status(true);
    Activity a(1, ActivityKind::Deposit, &e);
    a.amount(10);
    CHECK(!db.process_transaction(a));
    CHECK(db.get_error_code() == 401);
}
