#include "MFA.h"

#include "Types.h"

#include <ctime>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>

namespace msb {

std::string MFA::issue_otp(const std::string& id) {
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<int> dist(0, 999999);

    std::ostringstream code;
    code << std::setw(6) << std::setfill('0') << dist(rng);

    user_id  = id;
    otp_code = code.str();
    is_valid = true;
    expiry_  = std::chrono::system_clock::now() + std::chrono::minutes(kOtpLifetimeMinutes);

    const std::time_t t = std::chrono::system_clock::to_time_t(expiry_);
    char buf[16];
    std::strftime(buf, sizeof buf, "%H:%M:%S", std::localtime(&t));
    expiry_time = buf;

    std::cout << "  <MFA> One-time passcode sent to " << id << "'s registered device (expires "
              << expiry_time << ").\n";
    return otp_code;
}

bool MFA::authenticate(const std::string& id, const std::string& code) {
    const bool ok = is_valid && id == user_id && code == otp_code &&
                    std::chrono::system_clock::now() <= expiry_;
    // One-time use: the code is consumed whether or not it matched.
    is_valid = false;
    otp_code.clear();
    return ok;
}

std::string MFA::get_user_id() const { return user_id; }
void MFA::set_user_id(const std::string& id) { user_id = id; }
std::string MFA::get_expiry_time() const { return expiry_time; }
bool MFA::get_is_valid() const { return is_valid; }
void MFA::set_is_valid(bool valid) { is_valid = valid; }

} // namespace msb
