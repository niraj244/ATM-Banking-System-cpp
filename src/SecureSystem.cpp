#include "SecureSystem.h"

#include "Error_Handling.h"
#include "MFA.h"
#include "Types.h"

#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace msb {

namespace {
std::size_t hash_password(const std::string& pw) { return std::hash<std::string>{}(pw); }
} // namespace

SecureSystem::SecureSystem(std::string system_name, MFA* mfa, Error_Handling* errors)
    : mfa_(mfa), errors_(errors), system_name_(std::move(system_name)) {}

void SecureSystem::provision_user(const std::string& username, const std::string& password,
                                  const std::string& access_level) {
    if (!is_valid_level(access_level)) {
        throw std::invalid_argument(system_name_ + ": invalid access level '" + access_level + "'");
    }
    users_[username] = Credential{hash_password(password), access_level};
}

bool SecureSystem::authenticate(const std::string& username, const std::string& password,
                                const std::string& otp) {
    auto it = users_.find(username);
    if (it == users_.end()) {
        errors_->access_denied(system_name_ + ": invalid username or password");
        return false;
    }

    Credential& cred = it->second;
    if (cred.locked) {
        errors_->lock();
        return false;
    }
    if (cred.password_hash != hash_password(password)) {
        errors_->access_denied(system_name_ + ": invalid username or password");
        if (++cred.failed_attempts >= kMaxLoginAttempts) {
            cred.locked = true;
            errors_->lock();
        }
        return false;
    }
    if (!mfa_->authenticate(username, otp)) {
        cred.locked = true; // spec: lock() is triggered when invalid_2FA() occurs
        errors_->invalid_MFA();
        return false;
    }

    cred.failed_attempts = 0;
    username_            = username;
    access_level_        = cred.access_level;
    session_active_      = true;
    last_login_time_     = now_timestamp();
    log(username + " logged in (" + access_level_ + ") with password + MFA.");
    return true;
}

void SecureSystem::logout() {
    if (!session_active_) return;
    log(username_ + " logged out.");
    session_active_ = false;
    username_.clear();
    access_level_.clear();
}

bool SecureSystem::require(const std::vector<std::string>& allowed, const std::string& operation) const {
    if (!session_active_) {
        errors_->access_denied(system_name_ + "::" + operation + "() requires authenticate() first");
        return false;
    }
    if (std::find(allowed.begin(), allowed.end(), access_level_) == allowed.end()) {
        errors_->access_denied(system_name_ + "::" + operation + "() is not permitted for role " +
                               access_level_);
        return false;
    }
    return true;
}

bool SecureSystem::remove_user(const std::string& username) { return users_.erase(username) > 0; }

void SecureSystem::log(const std::string& text) const {
    std::cout << "  <" << system_name_ << "> " << text << '\n';
}

std::string SecureSystem::get_username() const { return username_; }
std::string SecureSystem::get_access_level() const { return access_level_; }
bool SecureSystem::get_session_active() const { return session_active_; }
std::string SecureSystem::get_last_login_time() const { return last_login_time_; }

} // namespace msb
