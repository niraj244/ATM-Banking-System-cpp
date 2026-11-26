// ATM_OS.h — the ATM's embedded operating system (UML: composed by ATM, 1 -- 1).
// Branch Managers (BM/ABM) run reports and manage users; ATM Vendor Techs
// run diagnostics. Constraint: authenticate() must succeed first.
#pragma once

#include "SecureSystem.h"
#include "Types.h"

#include <string>

namespace msb {

class DB_Interface;

class ATM_OS : public SecureSystem {
public:
    ATM_OS(DB_Interface* db, MFA* mfa, Error_Handling* errors);

    bool access_report();                              // BM / ABM
    bool diagnostics(DiagnosticStep step);             // VendorTech
    bool administer_users(const std::string& action,   // BM / ABM: "add" | "remove"
                          const std::string& username,
                          const std::string& password = "",
                          const std::string& level    = "ABM");

    std::string get_diagnostic_log() const;
    std::string get_report_data() const;

protected:
    bool is_valid_level(const std::string& level) const override; // "BM", "ABM", "VendorTech"

private:
    DB_Interface* db_;
    std::string   diagnostic_log;
    std::string   report_data;
};

} // namespace msb
