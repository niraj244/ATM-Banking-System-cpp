// DB_Interface.h — the ATM's gateway to the central Oracle database.
// This implementation simulates the database with an in-memory store so the
// project builds and runs standalone.
// Constraints: connection_status must be TRUE before processing transactions;
//              authenticate() sets user_type from debit card + PIN.
#pragma once

#include "Types.h"

#include <map>
#include <string>
#include <vector>

namespace msb {

class Activity;

enum class AuthResult { Success, InvalidPin, CardLocked, UnknownCard };

struct CustomerRecord {
    std::string                   pin;  // demo only — production stores a salted hash
    UserType                      type = UserType::Unknown;
    std::map<AccountType, double> accounts; // loans hold the amount owed
    double                        withdrawn_today     = 0.0;
    int                           failed_pin_attempts = 0;
    bool                          locked              = false;
    Preferences                   prefs;
};

class DB_Interface {
public:
    explicit DB_Interface(std::string db_address = "MSB_DB_Server");

    void register_card(const std::string& card_number, CustomerRecord record); // seeding

    // Main operations
    AuthResult authenticate(const std::string& card_number, const std::string& pin);
    void       cancel_session();
    void       communicate_DB(const std::string& message);
    bool       process_transaction(const Activity& activity);
    void       transfer_selected();
    void       log_accounting(const Activity& activity);
    void       update_accounting(const Activity& activity);
    UserType   user_type() const;

    // Queries for the active session
    bool        has_account(AccountType account) const;
    double      balance(AccountType account) const;
    double      withdrawn_today() const;
    Preferences preferences() const;
    void        save_preferences(const Preferences& prefs);

    // Card administration
    int  failed_attempts(const std::string& card_number) const;
    void lock_card(const std::string& card_number);

    // Logs (read by DB_OS / ATM_OS)
    const std::vector<std::string>& activity_log() const;
    const std::vector<std::string>& accounting_ledger() const;

    // Getters / setters
    bool        get_connection_status() const;
    void        set_connection_status(bool status);
    std::string get_session_ID() const;
    void        set_session_ID(const std::string& id);
    int         get_error_code() const;
    void        set_error_code(int code);
    std::string get_last_transaction() const;
    std::string get_db_address() const;

private:
    CustomerRecord*       active();
    const CustomerRecord* active() const;

    bool        connection_status = false;
    std::string session_ID;
    UserType    user_type_value = UserType::Unknown; // "Non-MSB", "MSB", "MSB Preferred"
    std::string last_transaction;
    int         error_code = 0;
    std::string db_address;

    std::map<std::string, CustomerRecord> customers_;
    std::string                           active_card_;
    std::vector<std::string>              activity_log_;
    std::vector<std::string>              accounting_ledger_;
    int                                   session_counter_ = 0;
};

} // namespace msb
