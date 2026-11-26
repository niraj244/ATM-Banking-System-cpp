// Tests for staff-facing security: physical cabinet access, ATM_OS and DB_OS
// login with MFA, lockout, and role-based authorization.

#include "ATM.h"
#include "DB_Interface.h"
#include "DB_OS.h"
#include "Error_Handling.h"
#include "MFA.h"
#include "test_framework.h"

#include <stdexcept>

using namespace msb;

namespace {

struct Branch {
    DB_Interface   db;
    Error_Handling errors;
    MFA            mfa;
    ATM            atm;

    Branch() : atm(7, "Test Branch", "SERVICE-KEY", 1000.0, &db, &mfa, &errors) {
        atm.os().provision_user("bm", "bm-pass", "BM");
        atm.os().provision_user("tech", "tech-pass", "VendorTech");

        CustomerRecord c;
        c.pin      = "1234";
        c.type     = UserType::MSB;
        c.accounts = {{AccountType::Checking, 100.0}};
        db.register_card("4000000000000001", c);
    }

    bool login(const std::string& user, const std::string& pw) {
        return atm.os().authenticate(user, pw, mfa.issue_otp(user));
    }
};

} // namespace

// ---------------- Physical access / MONEY MANAGEMENT ----------------

TEST_CASE(refill_requires_verified_cabinet_access) {
    Branch b;
    CHECK(!b.atm.refill_cash(1000));
    CHECK(!b.atm.verify_access("wrong-key"));
    CHECK(b.atm.verify_access("SERVICE-KEY"));
    CHECK(b.atm.getStatus() == "maintenance");
    CHECK(b.atm.refill_cash(1000));
    CHECK_MONEY(b.atm.inventory(), 2000.0);
    CHECK(!b.atm.refill_cash(15)); // cash is loaded in $10 bills

    b.atm.secure_access();
    CHECK(b.atm.getStatus() == "active");
    CHECK(!b.atm.refill_cash(100));
}

TEST_CASE(customers_cannot_log_in_during_maintenance) {
    Branch b;
    CHECK(b.atm.verify_access("SERVICE-KEY"));
    CHECK(!b.atm.insert_card("4000000000000001", "1234"));
    b.atm.secure_access();
    CHECK(b.atm.insert_card("4000000000000001", "1234"));
}

TEST_CASE(atm_status_only_accepts_known_values) {
    Branch b;
    CHECK(b.atm.setStatus("out_of_service"));
    CHECK(!b.atm.setStatus("broken"));
    CHECK(b.atm.getStatus() == "out_of_service");
}

// ---------------- ATM_OS ----------------

TEST_CASE(atm_os_requires_authentication) {
    Branch b;
    CHECK(!b.atm.os().access_report());
    CHECK(!b.atm.os().diagnostics(DiagnosticStep::Check));
    CHECK(b.errors.get_error_code() == 403);
}

TEST_CASE(branch_manager_can_report_but_not_diagnose) {
    Branch b;
    CHECK(b.login("bm", "bm-pass"));
    CHECK(b.atm.os().access_report());
    CHECK(!b.atm.os().diagnostics(DiagnosticStep::Check));
}

TEST_CASE(vendor_tech_can_diagnose_but_not_report) {
    Branch b;
    CHECK(b.login("tech", "tech-pass"));
    CHECK(b.atm.os().diagnostics(DiagnosticStep::Check));
    CHECK(b.atm.os().diagnostics(DiagnosticStep::Report));
    CHECK(!b.atm.os().access_report());
    CHECK(!b.atm.os().administer_users("add", "intruder", "x", "BM"));
    CHECK(!b.atm.os().get_diagnostic_log().empty());
}

TEST_CASE(branch_manager_can_provision_new_staff) {
    Branch b;
    CHECK(b.login("bm", "bm-pass"));
    CHECK(b.atm.os().administer_users("add", "abm", "abm-pass", "ABM"));
    b.atm.os().logout();
    CHECK(b.login("abm", "abm-pass"));
    CHECK(b.atm.os().get_access_level() == "ABM");
}

TEST_CASE(three_bad_passwords_lock_staff_account) {
    Branch b;
    for (int i = 0; i < 3; ++i) CHECK(!b.login("bm", "guess"));
    CHECK(!b.login("bm", "bm-pass")); // correct password is now refused
    CHECK(b.errors.get_is_locked());
}

TEST_CASE(replayed_mfa_code_locks_staff_account) {
    Branch b;
    const std::string otp = b.mfa.issue_otp("bm");
    CHECK(b.atm.os().authenticate("bm", "bm-pass", otp));
    b.atm.os().logout();
    CHECK(!b.atm.os().authenticate("bm", "bm-pass", otp)); // replay
    CHECK(!b.login("bm", "bm-pass"));                     // account locked
}

TEST_CASE(securing_the_cabinet_logs_staff_out) {
    Branch b;
    CHECK(b.atm.verify_access("SERVICE-KEY"));
    CHECK(b.login("tech", "tech-pass"));
    b.atm.secure_access();
    CHECK(!b.atm.os().get_session_active());
}

TEST_CASE(provisioning_rejects_unknown_roles) {
    Branch b;
    bool threw = false;
    try {
        b.atm.os().provision_user("x", "y", "Janitor");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

// ---------------- DB_OS (SYSTEM INTERFACE) ----------------

TEST_CASE(db_os_enforces_admin_and_employee_roles) {
    Branch b;
    DB_OS db_os(&b.mfa, &b.errors);
    db_os.provision_user("admin", "admin-pass", "admin");
    db_os.provision_user("clerk", "clerk-pass", "employee");

    CHECK(!db_os.access_logs(b.db)); // not logged in

    CHECK(db_os.authenticate("clerk", "clerk-pass", b.mfa.issue_otp("clerk")));
    CHECK(db_os.access_logs(b.db));
    CHECK(db_os.export_logs(b.db, "audit.csv"));
    CHECK(!db_os.administer_users("add", "new", "pw", "employee"));
    db_os.logout();

    CHECK(db_os.authenticate("admin", "admin-pass", b.mfa.issue_otp("admin")));
    CHECK(db_os.administer_users("add", "auditor", "pw", "employee"));
    CHECK(db_os.administer_users("remove", "clerk"));
    db_os.logout();
    CHECK(!db_os.access_logs(b.db));
}
