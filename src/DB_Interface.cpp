#include "DB_Interface.h"

#include "Activity.h"

#include <iostream>
#include <utility>

namespace msb {

DB_Interface::DB_Interface(std::string address) : db_address(std::move(address)) {}

void DB_Interface::register_card(const std::string& card_number, CustomerRecord record) {
    customers_[card_number] = std::move(record);
}

CustomerRecord* DB_Interface::active() {
    auto it = customers_.find(active_card_);
    return it == customers_.end() ? nullptr : &it->second;
}

const CustomerRecord* DB_Interface::active() const {
    auto it = customers_.find(active_card_);
    return it == customers_.end() ? nullptr : &it->second;
}

AuthResult DB_Interface::authenticate(const std::string& card_number, const std::string& pin) {
    auto it = customers_.find(card_number);
    if (it == customers_.end()) return AuthResult::UnknownCard;

    CustomerRecord& rec = it->second;
    if (rec.locked) {
        communicate_DB("LOGIN REFUSED (card locked) " + mask_card(card_number));
        return AuthResult::CardLocked;
    }
    if (rec.pin != pin) {
        ++rec.failed_pin_attempts;
        communicate_DB("FAILED PIN " + mask_card(card_number) + " attempt " +
                       std::to_string(rec.failed_pin_attempts));
        return AuthResult::InvalidPin;
    }

    rec.failed_pin_attempts = 0;
    active_card_            = card_number;
    user_type_value         = rec.type;
    session_ID              = "S" + std::to_string(++session_counter_);
    communicate_DB("LOGIN " + mask_card(card_number) + " as " + to_string(rec.type));
    return AuthResult::Success;
}

void DB_Interface::cancel_session() {
    if (active_card_.empty()) return;
    communicate_DB("LOGOUT " + mask_card(active_card_));
    active_card_.clear();
    session_ID.clear();
    user_type_value = UserType::Unknown;
}

void DB_Interface::communicate_DB(const std::string& message) {
    activity_log_.push_back("[" + now_timestamp() + "] " + db_address + " " +
                            (session_ID.empty() ? "-" : session_ID) + " " + message);
}

bool DB_Interface::process_transaction(const Activity& a) {
    if (!connection_status) {
        error_code = 503;
        std::cout << "  <DB_Interface> No connection to " << db_address << "; transaction aborted.\n";
        return false;
    }
    CustomerRecord* rec = active();
    if (rec == nullptr) {
        error_code = 401;
        return false;
    }

    const double amount = a.get_amount();
    const double fee    = a.get_fee();
    switch (a.get_kind()) {
        case ActivityKind::Withdrawal:
            // Drawing on a consumer loan increases the amount owed (line of credit).
            if (is_loan(a.get_source())) rec->accounts[a.get_source()] += amount + fee;
            else                          rec->accounts[a.get_source()] -= amount + fee;
            rec->withdrawn_today += amount;
            break;
        case ActivityKind::Deposit:
            rec->accounts[a.get_destination()] += amount - fee;
            break;
        case ActivityKind::Transfer:
            rec->accounts[a.get_source()] -= amount;
            // Paying toward a loan reduces the amount owed.
            if (is_loan(a.get_destination())) rec->accounts[a.get_destination()] -= amount;
            else                               rec->accounts[a.get_destination()] += amount;
            break;
        case ActivityKind::BalanceInquiry:
        case ActivityKind::Preferences:
            break;
    }

    last_transaction = a.summary();
    error_code       = 0;
    communicate_DB("TXN " + last_transaction);
    update_accounting(a);
    log_accounting(a);
    return true;
}

void DB_Interface::transfer_selected() {
    last_transaction = "TRANSFER (pending)";
    communicate_DB("TRANSFER SELECTED");
}

void DB_Interface::log_accounting(const Activity& a) {
    communicate_DB("ACCOUNTING LOGGED #" + std::to_string(a.get_transaction_id()));
}

void DB_Interface::update_accounting(const Activity& a) {
    accounting_ledger_.push_back(now_timestamp() + " " + mask_card(active_card_) + " " + a.summary());
}

UserType DB_Interface::user_type() const { return user_type_value; }

bool DB_Interface::has_account(AccountType account) const {
    const CustomerRecord* rec = active();
    return rec != nullptr && rec->accounts.count(account) > 0;
}

double DB_Interface::balance(AccountType account) const {
    const CustomerRecord* rec = active();
    if (rec == nullptr) return 0.0;
    auto it = rec->accounts.find(account);
    return it == rec->accounts.end() ? 0.0 : it->second;
}

double DB_Interface::withdrawn_today() const {
    const CustomerRecord* rec = active();
    return rec == nullptr ? 0.0 : rec->withdrawn_today;
}

Preferences DB_Interface::preferences() const {
    const CustomerRecord* rec = active();
    return rec == nullptr ? Preferences{} : rec->prefs;
}

void DB_Interface::save_preferences(const Preferences& prefs) {
    if (CustomerRecord* rec = active()) rec->prefs = prefs;
}

int DB_Interface::failed_attempts(const std::string& card_number) const {
    auto it = customers_.find(card_number);
    return it == customers_.end() ? 0 : it->second.failed_pin_attempts;
}

void DB_Interface::lock_card(const std::string& card_number) {
    auto it = customers_.find(card_number);
    if (it == customers_.end()) return;
    it->second.locked = true;
    communicate_DB("CARD LOCKED " + mask_card(card_number));
}

const std::vector<std::string>& DB_Interface::activity_log() const { return activity_log_; }
const std::vector<std::string>& DB_Interface::accounting_ledger() const { return accounting_ledger_; }

bool DB_Interface::get_connection_status() const { return connection_status; }
void DB_Interface::set_connection_status(bool status) { connection_status = status; }
std::string DB_Interface::get_session_ID() const { return session_ID; }
void DB_Interface::set_session_ID(const std::string& id) { session_ID = id; }
int DB_Interface::get_error_code() const { return error_code; }
void DB_Interface::set_error_code(int code) { error_code = code; }
std::string DB_Interface::get_last_transaction() const { return last_transaction; }
std::string DB_Interface::get_db_address() const { return db_address; }

} // namespace msb
