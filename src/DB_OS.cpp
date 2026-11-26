#include "DB_OS.h"

#include "DB_Interface.h"

#include <iostream>

namespace msb {

DB_OS::DB_OS(MFA* mfa, Error_Handling* errors) : SecureSystem("DB_OS", mfa, errors) {}

bool DB_OS::is_valid_level(const std::string& level) const {
    return level == "admin" || level == "employee";
}

bool DB_OS::access_logs(const DB_Interface& db, std::size_t last_n) const {
    if (!require({"admin", "employee"}, "access_logs")) return false;

    const auto& logs  = db.activity_log();
    const std::size_t start = logs.size() > last_n ? logs.size() - last_n : 0;
    log("Activity log: " + std::to_string(logs.size()) + " entries (showing last " +
        std::to_string(logs.size() - start) + "):");
    for (std::size_t i = start; i < logs.size(); ++i) std::cout << "      " << logs[i] << '\n';
    return true;
}

bool DB_OS::export_logs(const DB_Interface& db, const std::string& destination) const {
    if (!require({"admin", "employee"}, "export_logs")) return false;
    log("Exported " + std::to_string(db.activity_log().size()) + " log entries and " +
        std::to_string(db.accounting_ledger().size()) + " ledger rows to " + destination + ".");
    return true;
}

bool DB_OS::administer_users(const std::string& action, const std::string& username,
                             const std::string& password, const std::string& level) {
    if (!require({"admin"}, "administer_users")) return false;
    if (action == "add") {
        provision_user(username, password, level);
        log("DB user '" + username + "' provisioned as " + level + ".");
        return true;
    }
    if (action == "remove" && remove_user(username)) {
        log("DB user '" + username + "' removed.");
        return true;
    }
    log("administer_users: nothing to do for action '" + action + "'.");
    return false;
}

} // namespace msb
