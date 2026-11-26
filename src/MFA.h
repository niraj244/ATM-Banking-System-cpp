// MFA.h — multi-factor (2FA) one-time passcodes for staff logins to
// ATM_OS and DB_OS.
// Constraint: an OTP expires after 5 minutes or after one authentication attempt.
#pragma once

#include <chrono>
#include <string>

namespace msb {

class MFA {
public:
    // Generates a 6-digit OTP. Returning it simulates delivery to the user's device.
    std::string issue_otp(const std::string& user_id);

    // Verifies and consumes the current OTP.
    bool authenticate(const std::string& user_id, const std::string& code);

    // Getters / setters
    std::string get_user_id() const;
    void        set_user_id(const std::string& id);
    std::string get_expiry_time() const;
    bool        get_is_valid() const;
    void        set_is_valid(bool valid);

private:
    std::string                           user_id;
    std::string                           otp_code;   // never exposed via a getter
    std::string                           expiry_time;
    bool                                  is_valid = false;
    std::chrono::system_clock::time_point expiry_;
};

} // namespace msb
