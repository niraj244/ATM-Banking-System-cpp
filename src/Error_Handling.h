// Error_Handling.h — centralised error reporting shared across the ATM,
// ATM_OS, DB_OS and Activity objects (UML: aggregation from ATM).
#pragma once

#include <string>

namespace msb {

class Error_Handling {
public:
    // Error operations (from the class diagram)
    void invalid_amount(const std::string& reason);
    void call_bank();
    void insufficient_funds();
    void invalid_MFA();          // per spec, an invalid MFA code also triggers lock()
    void lock();
    void not_zero();

    // Additional operations used by the controller
    void invalid_pin();
    void access_denied(const std::string& reason);
    void reset();

    // Getters / setters
    int         get_error_code() const;
    void        set_error_code(int code);
    std::string get_error_message() const;
    void        set_error_message(const std::string& msg);
    int         get_retry_count() const;
    void        set_retry_count(int count); // clamped to 0..3
    bool        get_is_locked() const;
    void        set_is_locked(bool locked);
    std::string get_timestamp() const;

private:
    void raise(int code, const std::string& message);

    int         error_code  = 0;
    std::string error_message;
    int         retry_count = 0;     // 0 <= retry_count <= 3
    bool        is_locked   = false;
    std::string timestamp;
};

} // namespace msb
