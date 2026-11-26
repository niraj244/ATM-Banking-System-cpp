// DB_OS.h — the central database operating system used by MSB employees
// (SYSTEM INTERFACE use case) to manage DB users and view/export logs.
// Constraint: authenticate() must succeed before access_logs() or administer_users().
#pragma once

#include "SecureSystem.h"

#include <string>

namespace msb {

class DB_Interface;

class DB_OS : public SecureSystem {
public:
    DB_OS(MFA* mfa, Error_Handling* errors);

    bool access_logs(const DB_Interface& db, std::size_t last_n = 8) const; // admin / employee
    bool export_logs(const DB_Interface& db, const std::string& destination) const;
    bool administer_users(const std::string& action,                         // admin only
                          const std::string& username,
                          const std::string& password = "",
                          const std::string& level    = "employee");

protected:
    bool is_valid_level(const std::string& level) const override; // "admin", "employee"
};

} // namespace msb
