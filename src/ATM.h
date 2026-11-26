// ATM.h — the physical Automated Teller Machine and the session controller
// that coordinates its collaborators, following the communication diagrams.
//
// UML relationships implemented here:
//   ATM ◆── Screen          composition  (owned by value)
//   ATM ◆── ATM_OS          composition  (owned by value)
//   ATM ◇── Error_Handling  aggregation  (shared, outlives the ATM)
//   ATM ─── DB_Interface    association  (1 -- 1)
//   ATM ─── Activity        association  (1 -- 0..*)
//
// Constraint: verify_access() must return TRUE before maintenance/refilling.
#pragma once

#include "ATM_OS.h"
#include "Activity.h"
#include "Screen.h"
#include "Types.h"

#include <cstddef>
#include <string>
#include <vector>

namespace msb {

class DB_Interface;
class Error_Handling;
class MFA;

class ATM {
public:
    ATM(int atm_id, std::string location, const std::string& service_key, double cash_available,
        DB_Interface* db, MFA* mfa, Error_Handling* errors);

    // ---- Physical access (MONEY MANAGEMENT / ATM REPORTS / ATM O/S) ----
    bool   verify_access(const std::string& key);
    void   secure_access();
    bool   refill_cash(double amount);
    double inventory() const;

    // ---- Customer session (AUTHENTICATE + transaction use cases) ----
    bool insert_card(const std::string& card_number, const std::string& pin);
    bool withdraw(AccountType from, double amount);
    bool withdraw_fast_cash();
    bool deposit(AccountType to, double amount, DepositMethod method);
    bool transfer(AccountType from, AccountType to, double amount);
    bool view_balance(AccountType account);
    bool set_preferences(const Preferences& prefs);
    void end_session(ReceiptType receipt);
    void cancel();
    void lock_user();

    // ---- Components ----
    Screen& screen();
    ATM_OS& os();

    // ---- Getters / setters ----
    int         getATM_ID() const;
    void        setATM_ID(int id);
    std::string getStatus() const;
    bool        setStatus(const std::string& new_status); // "active" | "maintenance" | "out_of_service"
    bool        isSessionActive() const;
    std::string getLocation() const;

private:
    bool require_customer_session();
    int  next_transaction_id();
    void record(const Activity& activity);

    int         atm_ID;
    std::string location;
    std::string status          = "active";
    bool        access_verified = false;
    bool        session_active  = false;
    double      cash_available;                         // >= 0
    double      daily_limit     = kDailyWithdrawalLimit; // <= 500
    std::size_t service_key_hash_;

    DB_Interface*   db_;      // association
    Error_Handling* errors_;  // aggregation
    Screen          screen_;  // composition
    ATM_OS          os_;      // composition

    std::vector<Activity> activities_;      // 0..* per ATM
    std::size_t           session_start_ = 0;
    int                   next_id_       = 1001;
    std::string           card_;
};

} // namespace msb
