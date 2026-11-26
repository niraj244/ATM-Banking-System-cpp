#include "Error_Handling.h"

#include "Types.h"

#include <algorithm>
#include <iostream>

namespace msb {

void Error_Handling::raise(int code, const std::string& message) {
    error_code    = code;
    error_message = message;
    timestamp     = now_timestamp();
    std::cout << "  !! [E" << code << "] " << message << '\n';
}

void Error_Handling::invalid_amount(const std::string& reason) {
    raise(100, "INVALID AMOUNT: " + reason);
}

void Error_Handling::insufficient_funds() {
    raise(101, "INSUFFICIENT FUNDS for this transaction.");
}

void Error_Handling::not_zero() {
    raise(102, "Error: cannot zero out your account.");
}

void Error_Handling::invalid_pin() {
    raise(200, "INVALID PIN NUMBER (attempt " + std::to_string(retry_count) + " of " +
                   std::to_string(kMaxPinAttempts) + "). 3 invalid attempts locks your card.");
}

void Error_Handling::invalid_MFA() {
    raise(201, "INVALID or EXPIRED one-time passcode.");
    lock();
}

void Error_Handling::lock() {
    is_locked = true;
    raise(300, "ACCESS LOCKED. Contact system administrator for login assistance.");
}

void Error_Handling::call_bank() {
    raise(301, "Please call the number on the back of your card for support.");
}

void Error_Handling::access_denied(const std::string& reason) {
    raise(403, "ACCESS DENIED: " + reason);
}

void Error_Handling::reset() {
    error_code  = 0;
    error_message.clear();
    retry_count = 0;
    is_locked   = false;
}

int Error_Handling::get_error_code() const { return error_code; }
void Error_Handling::set_error_code(int code) { error_code = code; }
std::string Error_Handling::get_error_message() const { return error_message; }
void Error_Handling::set_error_message(const std::string& msg) { error_message = msg; }
int Error_Handling::get_retry_count() const { return retry_count; }
void Error_Handling::set_retry_count(int count) { retry_count = std::clamp(count, 0, kMaxPinAttempts); }
bool Error_Handling::get_is_locked() const { return is_locked; }
void Error_Handling::set_is_locked(bool locked) { is_locked = locked; }
std::string Error_Handling::get_timestamp() const { return timestamp; }

} // namespace msb
