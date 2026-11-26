#include "ATM.h"

#include "DB_Interface.h"
#include "Error_Handling.h"

#include <cmath>
#include <functional>
#include <utility>

namespace msb {

namespace {

constexpr double kCentEpsilon = 0.005;

bool is_multiple_of(double amount, double step) {
    const double r = std::fmod(amount, step);
    return r < kCentEpsilon || step - r < kCentEpsilon;
}

// Which accounts each customer tier may withdraw from.
bool can_withdraw_from(UserType type, AccountType a) {
    switch (type) {
        case UserType::MSBPreferred:
            return a == AccountType::Checking || a == AccountType::Savings ||
                   a == AccountType::MoneyMarket || a == AccountType::ConsumerLoan;
        case UserType::MSB:
            return a == AccountType::Checking || a == AccountType::Savings || a == AccountType::MoneyMarket;
        case UserType::NonMSB:
            return a == AccountType::Checking || a == AccountType::Savings;
        case UserType::Unknown:
            break;
    }
    return false;
}

bool can_deposit_to(UserType type, AccountType a) {
    if (type == UserType::NonMSB) return a == AccountType::Checking || a == AccountType::Savings;
    return a == AccountType::Checking || a == AccountType::Savings || a == AccountType::MoneyMarket;
}

bool is_transfer_source(AccountType a) {
    return a == AccountType::Checking || a == AccountType::Savings || a == AccountType::MoneyMarket;
}

bool is_transfer_destination(AccountType a) { return is_transfer_source(a) || is_loan(a); }

} // namespace

ATM::ATM(int atm_id, std::string loc, const std::string& service_key, double cash,
         DB_Interface* db, MFA* mfa, Error_Handling* errors)
    : atm_ID(atm_id),
      location(std::move(loc)),
      cash_available(cash < 0 ? 0 : cash),
      service_key_hash_(std::hash<std::string>{}(service_key)),
      db_(db),
      errors_(errors),
      os_(db, mfa, errors) {
    db_->set_connection_status(true);
}

// ===================== Physical access =====================

bool ATM::verify_access(const std::string& key) {
    if (std::hash<std::string>{}(key) != service_key_hash_) {
        errors_->access_denied("invalid ATM service key");
        return false;
    }
    access_verified = true;
    status          = "maintenance";
    screen_.message("Cabinet unlocked - ATM #" + std::to_string(atm_ID) + " in maintenance mode.");
    db_->communicate_DB("ATM " + std::to_string(atm_ID) + " CABINET OPENED");
    return true;
}

void ATM::secure_access() {
    access_verified = false;
    status          = "active";
    os_.logout();
    screen_.message("Cabinet locked and secured - ATM back in service.");
    db_->communicate_DB("ATM " + std::to_string(atm_ID) + " CABINET SECURED");
}

bool ATM::refill_cash(double amount) {
    if (!access_verified) {
        errors_->access_denied("verify_access() must succeed before refilling cash");
        return false;
    }
    if (amount <= 0 || !is_multiple_of(amount, 10.0)) {
        errors_->invalid_amount("cash is loaded in $10 bills");
        return false;
    }
    cash_available += amount;
    screen_.message("Loaded " + format_money(amount) + ". Money stack now " + format_money(cash_available) + ".");
    db_->communicate_DB("CASH REFILL " + format_money(amount));
    return true;
}

double ATM::inventory() const { return cash_available; }

// ===================== Customer session =====================

bool ATM::insert_card(const std::string& card_number, const std::string& pin) {
    if (session_active) {
        screen_.message("A session is already in progress.");
        return false;
    }
    if (status != "active") {
        errors_->access_denied("ATM is currently " + status);
        return false;
    }

    screen_.display_logon_screen();
    screen_.capture_debit_card_info_PIN(card_number, pin);
    card_ = card_number;

    switch (db_->authenticate(card_number, pin)) {
        case AuthResult::Success: {
            session_active = true;
            session_start_ = activities_.size();
            errors_->reset();
            const UserType type = db_->user_type();
            if (type == UserType::MSBPreferred) screen_.preferred_cust();
            else if (type == UserType::MSB)     screen_.msb_cust();
            else                                screen_.non_msb_cust();
            screen_.display_main_menu(type);
            return true;
        }
        case AuthResult::InvalidPin: {
            const int attempts = db_->failed_attempts(card_number);
            errors_->set_retry_count(attempts);
            errors_->invalid_pin();
            if (attempts >= kMaxPinAttempts) lock_user();
            break;
        }
        case AuthResult::CardLocked:
            screen_.lock_user();
            errors_->call_bank();
            break;
        case AuthResult::UnknownCard:
            errors_->access_denied("card not recognized");
            break;
    }
    card_.clear();
    return false;
}

void ATM::lock_user() {
    db_->lock_card(card_);
    screen_.lock_user();
    errors_->lock();
    errors_->call_bank();
}

bool ATM::require_customer_session() {
    if (!session_active) {
        errors_->access_denied("no active customer session - insert card first");
        return false;
    }
    return true;
}

int ATM::next_transaction_id() { return next_id_++; }

void ATM::record(const Activity& activity) { activities_.push_back(activity); }

bool ATM::withdraw(AccountType from, double amount) {
    if (!require_customer_session()) return false;
    const UserType type = db_->user_type();
    screen_.display_menu_withdraw();

    if (!can_withdraw_from(type, from) || !db_->has_account(from)) {
        errors_->access_denied(to_string(type) + " customers cannot withdraw from " + to_string(from));
        return false;
    }

    Activity act(next_transaction_id(), ActivityKind::Withdrawal, errors_);
    act.withdrawal_account(from);
    if (!act.amount(amount)) return false;

    if (!is_multiple_of(amount, 10.0)) {
        errors_->invalid_amount("withdrawals must be in $10 increments");
        return false;
    }
    if (db_->withdrawn_today() + amount > daily_limit + kCentEpsilon) {
        errors_->invalid_amount("exceeds the $500 daily limit (" +
                                format_money(daily_limit - db_->withdrawn_today()) + " remaining today)");
        return false;
    }
    if (amount > cash_available) {
        errors_->invalid_amount("this ATM cannot dispense that amount right now");
        return false;
    }

    const double fee = act.service_fee(type);
    if (!is_loan(from)) {
        const double balance    = db_->balance(from);
        const double floor      = (type == UserType::MSBPreferred) ? -kPreferredOverdraftLimit : 0.0;
        const double after      = balance - amount - fee;
        if (after < floor - kCentEpsilon) {
            errors_->insufficient_funds();
            return false;
        }
        if (after < 0) screen_.message("Overdraft protection applied (MSB Preferred).");
    }

    if (fee > 0) screen_.service_fee(fee);
    screen_.confirm_amount(amount);
    if (!db_->process_transaction(act)) return false;

    cash_available -= amount;
    screen_.message("Dispensing " + format_money(amount) + ". Please take your cash.");
    record(act);
    screen_.another_transaction();
    return true;
}

bool ATM::withdraw_fast_cash() {
    if (!require_customer_session()) return false;
    const Preferences prefs = db_->preferences();
    if (db_->user_type() == UserType::NonMSB || prefs.fast_cash_amount == 0) {
        errors_->invalid_amount("no Fast Cash amount saved in ATM PREFERENCES");
        return false;
    }
    screen_.message("Fast Cash: " + format_money(prefs.fast_cash_amount) + " from " +
                    to_string(prefs.default_account));
    return withdraw(prefs.default_account, prefs.fast_cash_amount);
}

bool ATM::deposit(AccountType to, double amount, DepositMethod method) {
    if (!require_customer_session()) return false;
    const UserType type = db_->user_type();
    screen_.deposit_selected();
    screen_.deposit_method(method);

    if (!can_deposit_to(type, to) || !db_->has_account(to)) {
        errors_->access_denied(to_string(type) + " customers cannot deposit to " + to_string(to));
        return false;
    }

    Activity act(next_transaction_id(), ActivityKind::Deposit, errors_);
    act.deposit_account(to);
    act.set_deposit_method(method);
    if (!act.amount(amount)) return false;

    if (method == DepositMethod::Cash && !is_multiple_of(amount, 1.0)) {
        screen_.no_coins();
        errors_->invalid_amount("cash deposits accept bills only");
        return false;
    }
    if (method == DepositMethod::Check) {
        if (type == UserType::MSBPreferred) screen_.no_hold();
        else                                screen_.hold();
    }

    const double fee = act.service_fee(type);
    if (fee > 0) screen_.service_fee(fee);
    screen_.confirm_amount(amount);
    if (!db_->process_transaction(act)) return false;

    record(act);
    screen_.another_transaction();
    return true;
}

bool ATM::transfer(AccountType from, AccountType to, double amount) {
    if (!require_customer_session()) return false;
    const UserType type = db_->user_type();
    screen_.transfer_selected();

    if (type == UserType::NonMSB) {
        errors_->access_denied("TRANSFER is available to MSB customers only");
        return false;
    }
    if (from == to || !is_transfer_source(from) || !is_transfer_destination(to) ||
        !db_->has_account(from) || !db_->has_account(to)) {
        errors_->access_denied("transfers must go from Checking/Savings/Money Market to another "
                               "deposit account, a Consumer Loan, or a Mortgage you hold");
        return false;
    }
    db_->transfer_selected();

    screen_.display_menu_transfer(from, to, amount);
    const double balance = db_->balance(from);
    screen_.from_balance(balance);
    screen_.select_amount();

    Activity act(next_transaction_id(), ActivityKind::Transfer, errors_);
    act.withdrawal_account(from);
    act.deposit_account(to);
    if (!act.amount(amount)) return false;

    if (amount > balance + kCentEpsilon) {
        errors_->insufficient_funds();
        return false;
    }
    if (std::fabs(balance - amount) < kCentEpsilon) {
        errors_->not_zero();
        return false;
    }
    if (is_loan(to) && amount > db_->balance(to) + kCentEpsilon) {
        errors_->invalid_amount("payment exceeds the outstanding " + to_string(to) + " balance");
        return false;
    }

    screen_.confirm_amount(amount);
    screen_.confirm_transfer();
    if (!db_->process_transaction(act)) return false;

    record(act);
    screen_.another_transaction();
    return true;
}

bool ATM::view_balance(AccountType account) {
    if (!require_customer_session()) return false;
    screen_.display_view_menu();
    if (!db_->has_account(account)) {
        errors_->access_denied("no " + to_string(account) + " account on file");
        return false;
    }

    Activity act(next_transaction_id(), ActivityKind::BalanceInquiry, errors_);
    act.withdrawal_account(account);
    screen_.display_amount(account, db_->balance(account));
    if (!db_->process_transaction(act)) return false;
    record(act);
    return true;
}

bool ATM::set_preferences(const Preferences& prefs) {
    if (!require_customer_session()) return false;
    if (db_->user_type() == UserType::NonMSB) {
        errors_->access_denied("ATM PREFERENCES are available to MSB customers only");
        return false;
    }
    screen_.display_preferences_menu();

    Activity act(next_transaction_id(), ActivityKind::Preferences, errors_);
    act.default_language(prefs.language);
    if (prefs.fast_cash_amount != 0 && !act.fast_cash(prefs.fast_cash_amount)) return false;
    act.default_account(prefs.default_account);
    act.receipt(prefs.receipt);

    db_->save_preferences(act.get_preferences());
    if (!db_->process_transaction(act)) return false;
    screen_.message("Preferences saved and synced to all MSB ATMs.");
    record(act);
    return true;
}

void ATM::end_session(ReceiptType receipt) {
    if (!session_active) return;
    screen_.receipt_options();
    if (receipt == ReceiptType::None) {
        screen_.message("No receipt requested.");
    } else {
        for (std::size_t i = session_start_; i < activities_.size(); ++i) activities_[i].print(receipt);
    }
    screen_.transaction_complete();
    screen_.terminate_session();
    db_->cancel_session();
    session_active = false;
    card_.clear();
}

void ATM::cancel() {
    if (!session_active) return;
    screen_.cancel_session();
    screen_.terminate_session();
    db_->cancel_session();
    session_active = false;
    card_.clear();
}

// ===================== Components & accessors =====================

Screen& ATM::screen() { return screen_; }
ATM_OS& ATM::os() { return os_; }

int ATM::getATM_ID() const { return atm_ID; }
void ATM::setATM_ID(int id) { atm_ID = id; }
std::string ATM::getStatus() const { return status; }

bool ATM::setStatus(const std::string& new_status) {
    if (new_status != "active" && new_status != "maintenance" && new_status != "out_of_service") return false;
    status = new_status;
    return true;
}

bool ATM::isSessionActive() const { return session_active; }
std::string ATM::getLocation() const { return location; }

} // namespace msb
