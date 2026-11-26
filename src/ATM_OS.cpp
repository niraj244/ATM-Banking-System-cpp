#include "ATM_OS.h"

#include "DB_Interface.h"

#include <iostream>

namespace msb {

ATM_OS::ATM_OS(DB_Interface* db, MFA* mfa, Error_Handling* errors)
    : SecureSystem("ATM_OS", mfa, errors), db_(db) {}

bool ATM_OS::is_valid_level(const std::string& level) const {
    return level == "BM" || level == "ABM" || level == "VendorTech";
}

bool ATM_OS::access_report() {
    if (!require({"BM", "ABM"}, "access_report")) return false;

    db_->communicate_DB("ATM REPORT requested by " + get_username());
    const auto& ledger = db_->accounting_ledger();
    report_data = "ATM transaction report: " + std::to_string(ledger.size()) + " transaction(s)\n";
    for (const auto& line : ledger) report_data += "      " + line + "\n";

    log("Report generated for " + get_username() + ":");
    std::cout << "      " << report_data;
    return true;
}

bool ATM_OS::diagnostics(DiagnosticStep step) {
    if (!require({"VendorTech"}, "diagnostics")) return false;

    std::string result;
    switch (step) {
        case DiagnosticStep::Check:    result = "Running hardware self-test: card reader, dispenser, printer, network."; break;
        case DiagnosticStep::Findings: result = "Finding: receipt printer jam sensor reporting false positives."; break;
        case DiagnosticStep::Test:     result = "Testing recalibrated sensor in sandbox mode: 50/50 prints OK."; break;
        case DiagnosticStep::Fix:      result = "Applied sensor recalibration to production profile."; break;
        case DiagnosticStep::Report:   result = "RCA filed: sensor drift after firmware update; fix verified."; break;
    }
    diagnostic_log += "[" + to_string(step) + "] " + result + "\n";
    log("diagnostics(" + to_string(step) + "): " + result);
    return true;
}

bool ATM_OS::administer_users(const std::string& action, const std::string& username,
                              const std::string& password, const std::string& level) {
    if (!require({"BM", "ABM"}, "administer_users")) return false;
    if (action == "add") {
        provision_user(username, password, level);
        log("User '" + username + "' provisioned as " + level + ".");
        return true;
    }
    if (action == "remove" && remove_user(username)) {
        log("User '" + username + "' removed.");
        return true;
    }
    log("administer_users: nothing to do for action '" + action + "'.");
    return false;
}

std::string ATM_OS::get_diagnostic_log() const { return diagnostic_log; }
std::string ATM_OS::get_report_data() const { return report_data; }

} // namespace msb
