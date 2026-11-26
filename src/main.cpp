// main.cpp — scripted demo that walks through every use case in the
// MSB ATM specification: customer sessions for all three tiers, PIN lockout,
// money management, ATM reports, vendor diagnostics, and the DB system interface.

#include "ATM.h"
#include "DB_Interface.h"
#include "DB_OS.h"
#include "Error_Handling.h"
#include "MFA.h"

#include <iostream>
#include <string>

using namespace msb;

namespace {

void section(const std::string& title) {
    std::cout << "\n==================================================================\n"
              << "  " << title << '\n'
              << "==================================================================\n";
}

void seed(DB_Interface& db) {
    CustomerRecord preferred;
    preferred.pin      = "1234";
    preferred.type     = UserType::MSBPreferred;
    preferred.accounts = {{AccountType::Checking, 150.00},     {AccountType::Savings, 5000.00},
                          {AccountType::MoneyMarket, 12000.00}, {AccountType::CD, 25000.00},
                          {AccountType::Mortgage, 180000.00},   {AccountType::ConsumerLoan, 2500.00}};
    db.register_card("4000123412341111", preferred);

    CustomerRecord standard;
    standard.pin      = "4321";
    standard.type     = UserType::MSB;
    standard.accounts = {{AccountType::Checking, 800.00}, {AccountType::Savings, 300.00}};
    db.register_card("4000123412342222", standard);

    CustomerRecord external;
    external.pin      = "9999";
    external.type     = UserType::NonMSB;
    external.accounts = {{AccountType::Checking, 400.00}, {AccountType::Savings, 1000.00}};
    db.register_card("5100987698763333", external);
}

} // namespace

int main() {
    DB_Interface   db;      // central (simulated Oracle) database gateway
    Error_Handling errors;  // shared error handler (aggregated by the ATM)
    MFA            mfa;     // one-time passcode service
    DB_OS          db_os(&mfa, &errors);
    seed(db);

    ATM atm(7001, "MSB Main Street Branch", "MSB-KEY-7001", 10000.00, &db, &mfa, &errors);
    atm.os().provision_user("branch.manager", "Br@nch#2025", "BM");
    atm.os().provision_user("vendor.tech", "V3nd0r!Fix", "VendorTech");
    db_os.provision_user("db.admin", "Orac1e$Adm", "admin");

    // ------------------------------------------------------------------
    section("1. MSB Preferred customer - overdraft, no-hold check, loan payment, preferences");
    atm.insert_card("4000123412341111", "1234");
    atm.view_balance(AccountType::Checking);
    atm.withdraw(AccountType::Checking, 300);                       // overdraft protection
    atm.deposit(AccountType::Checking, 1200.00, DepositMethod::Check); // no hold
    atm.transfer(AccountType::Savings, AccountType::Mortgage, 1000);   // pay down mortgage
    atm.set_preferences({"Spanish", 100, AccountType::Checking, ReceiptType::Email});
    atm.withdraw_fast_cash();
    atm.view_balance(AccountType::Mortgage);
    atm.end_session(ReceiptType::Email);

    // ------------------------------------------------------------------
    section("2. MSB customer - $10 increments, $500 daily limit, transfer rules");
    atm.insert_card("4000123412342222", "4321");
    atm.withdraw(AccountType::Checking, 45);                      // not a $10 increment
    atm.withdraw(AccountType::Checking, 600);                     // over daily limit
    atm.withdraw(AccountType::Checking, 200);                     // OK
    atm.transfer(AccountType::Savings, AccountType::Checking, 500); // insufficient funds
    atm.transfer(AccountType::Savings, AccountType::Checking, 300); // would zero the account
    atm.transfer(AccountType::Savings, AccountType::Checking, 100); // OK
    atm.withdraw(AccountType::Checking, 310);                     // pushes past $500/day
    atm.end_session(ReceiptType::Paper);

    // ------------------------------------------------------------------
    section("3. Non-MSB customer - $3.50 service fee, no transfers, bills only");
    atm.insert_card("5100987698763333", "9999");
    atm.withdraw(AccountType::Checking, 100);                       // fee applied
    atm.transfer(AccountType::Checking, AccountType::Savings, 50);  // not allowed
    atm.deposit(AccountType::Savings, 20.75, DepositMethod::Cash);  // coins rejected
    atm.deposit(AccountType::Savings, 60.00, DepositMethod::Cash);  // fee applied
    atm.view_balance(AccountType::Savings);
    atm.end_session(ReceiptType::Text);

    // ------------------------------------------------------------------
    section("4. AUTHENTICATE - three invalid PINs lock the card");
    atm.insert_card("4000123412342222", "0000");
    atm.insert_card("4000123412342222", "1111");
    atm.insert_card("4000123412342222", "2222");
    atm.insert_card("4000123412342222", "4321"); // correct PIN, but the card is now locked

    // ------------------------------------------------------------------
    section("5. MONEY MANAGEMENT + ATM REPORTS - Branch Manager");
    atm.refill_cash(2000);                   // refused: cabinet not opened
    atm.verify_access("wrong-key");
    atm.verify_access("MSB-KEY-7001");
    std::cout << "  Money stack inventory: " << format_money(atm.inventory()) << '\n';
    atm.refill_cash(2000);
    atm.os().authenticate("branch.manager", "Br@nch#2025", mfa.issue_otp("branch.manager"));
    atm.os().access_report();
    atm.os().diagnostics(DiagnosticStep::Check); // refused: BM is not a vendor tech
    atm.os().logout();
    atm.secure_access();

    // ------------------------------------------------------------------
    section("6. ATM O/S - Vendor Tech diagnostics (BM on site)");
    atm.verify_access("MSB-KEY-7001");
    atm.os().authenticate("vendor.tech", "V3nd0r!Fix", mfa.issue_otp("vendor.tech"));
    for (DiagnosticStep step : {DiagnosticStep::Check, DiagnosticStep::Findings, DiagnosticStep::Test,
                                DiagnosticStep::Fix, DiagnosticStep::Report}) {
        atm.os().diagnostics(step);
    }
    atm.os().access_report(); // refused: vendor techs cannot read customer reports
    atm.secure_access();      // also logs the tech out

    // ------------------------------------------------------------------
    section("7. SYSTEM INTERFACE - DB administrator with MFA");
    db_os.access_logs(db);    // refused: not logged in
    const std::string otp = mfa.issue_otp("db.admin");
    db_os.authenticate("db.admin", "Orac1e$Adm", otp);
    db_os.access_logs(db);
    db_os.export_logs(db, "audit@msb.example (CSV)");
    db_os.administer_users("add", "db.auditor", "Aud1t!2025", "employee");
    db_os.logout();
    std::cout << "  Replaying the same one-time passcode:\n";
    db_os.authenticate("db.admin", "Orac1e$Adm", otp); // OTP already consumed -> locked

    section("Demo complete");
    return 0;
}
