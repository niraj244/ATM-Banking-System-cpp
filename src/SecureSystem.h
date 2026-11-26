// SecureSystem.h — abstract base class for the two staff-facing operating
// systems (ATM_OS and DB_OS). It factors out username/password + MFA login,
// lockout after repeated failures, and role-based authorization.
#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace msb {

class Error_Handling;
class MFA;

class SecureSystem {
public:
    SecureSystem(std::string system_name, MFA* mfa, Error_Handling* errors);
    virtual ~SecureSystem() = default;

    void provision_user(const std::string& username, const std::string& password,
                        const std::string& access_level);
    bool authenticate(const std::string& username, const std::string& password,
                      const std::string& otp);
    void logout();

    std::string get_username() const;
    std::string get_access_level() const;
    bool        get_session_active() const;
    std::string get_last_login_time() const;

protected:
    virtual bool is_valid_level(const std::string& level) const = 0;

    // Constraint: authenticate() must succeed before privileged operations run.
    bool require(const std::vector<std::string>& allowed_levels, const std::string& operation) const;
    bool remove_user(const std::string& username);
    void log(const std::string& text) const;

    MFA*            mfa_;
    Error_Handling* errors_;

private:
    struct Credential {
        std::size_t password_hash; // demo only — production would use a salted KDF
        std::string access_level;
        int         failed_attempts = 0;
        bool        locked          = false;
    };

    std::string                       system_name_;
    std::map<std::string, Credential> users_;
    std::string                       username_;
    std::string                       access_level_;
    bool                              session_active_ = false;
    std::string                       last_login_time_;
};

} // namespace msb
