#include "Screen.h"

#include <algorithm>
#include <iostream>

namespace msb {

void Screen::render(const std::string& screen, const std::string& text) {
    active_screen = screen; // replaces whatever was showing
    message_text  = text;
    ++screen_id;
    std::cout << "  [" << screen << "] " << text << '\n';
}

void Screen::message(const std::string& text) { render("NOTICE", text); }

// ---- Session & navigation ----
void Screen::display_logon_screen() {
    render("WELCOME", "Insert, tap your debit card, or tap your phone (NFC digital wallet).");
}

void Screen::capture_debit_card_info_PIN(const std::string& card, const std::string& /*pin*/) {
    render("ENTER PIN", "Card " + mask_card(card) + " read. PIN entered: ****");
}

void Screen::display_main_menu(UserType type) {
    const std::string options = (type == UserType::NonMSB)
        ? "Withdraw | Deposit | View Balance"
        : "Withdraw | Deposit | Transfer | View Balance | ATM Preferences";
    render("MAIN MENU", options);
}

void Screen::another_transaction() { render("CONTINUE", "Would you like another transaction?"); }
void Screen::cancel_session()      { render("CANCELLED", "Session cancelled by customer."); }
void Screen::terminate_session()   { render("GOODBYE", "Please take your card. Thank you for banking with MSB."); }
void Screen::transaction_complete() {
    render("COMPLETE", "Transaction completed. For assistance, call the number on the card.");
}
void Screen::receipt_options()     { render("RECEIPT", "Choose: Paper | Email | SMS | No receipt"); }
void Screen::forget_PW()           { render("FORGOT PASSWORD", "A reset link has been sent to your administrator."); }
void Screen::lock_user()           { render("CARD LOCKED", "Too many invalid PIN attempts. Your card has been locked."); }

// ---- Customer tier banners ----
void Screen::preferred_cust() { render("WELCOME", "Hello, MSB Preferred customer (overdraft protection active)."); }
void Screen::msb_cust()       { render("WELCOME", "Hello, MSB customer."); }
void Screen::non_msb_cust()   { render("WELCOME", "Hello! A $3.50 service fee applies to non-MSB transactions."); }

// ---- Withdrawal ----
void Screen::display_menu_withdraw() { render("WITHDRAW", "Select account and amount ($10 increments, $500 daily max)."); }

// ---- Deposit ----
void Screen::deposit_selected()               { render("DEPOSIT", "Select the account to deposit into."); }
void Screen::deposit_method(DepositMethod m)  { render("DEPOSIT", "Deposit method: " + to_string(m)); }
void Screen::no_hold()                        { render("DEPOSIT", "No hold - funds available immediately."); }
void Screen::hold() {
    render("DEPOSIT", std::to_string(kCheckHoldDays) + "-day hold placed on this check.");
}
void Screen::no_coins() {
    render("DEPOSIT", "This ATM only accepts bill denominations, no coins. Please check the amount and try again.");
}
void Screen::service_fee(double fee) { render("FEE", "A service fee of " + format_money(fee) + " applies."); }

// ---- Transfer ----
void Screen::transfer_selected() { render("TRANSFER", "Select FROM and TO accounts."); }
void Screen::display_menu_transfer(AccountType from, AccountType to, double amount) {
    render("TRANSFER", to_string(from) + " -> " + to_string(to) + " : " + format_money(amount));
}
void Screen::from_balance(double balance) { render("TRANSFER", "Available in FROM account: " + format_money(balance)); }
void Screen::select_amount()     { render("TRANSFER", "Enter transfer amount."); }
void Screen::confirm_transfer()  { render("TRANSFER", "Transfer confirmed."); }

// ---- Shared ----
void Screen::confirm_amount(double amount) { render("CONFIRM", "Amount " + format_money(amount) + " confirmed."); }

// ---- View balance ----
void Screen::display_view_menu() { render("BALANCE", "Select an account to view."); }
void Screen::display_amount(AccountType account, double balance) {
    const std::string label = is_loan(account) ? " (amount owed)" : "";
    render("BALANCE", to_string(account) + label + ": " + format_money(balance));
}

// ---- Preferences ----
void Screen::display_preferences_menu() {
    render("PREFERENCES", "Language | Fast Cash | Default Account | Receipt Type");
}

// ---- Getters / setters ----
void Screen::set_coordinate(int x, int y) { x_coordinate = x; y_coordinate = y; }
int Screen::get_x_coordinate() const { return x_coordinate; }
int Screen::get_y_coordinate() const { return y_coordinate; }
void Screen::set_color(unsigned hex) { color = hex & 0xFFFFFFu; }
unsigned Screen::get_color() const { return color; }
void Screen::set_brightness(int value) { brightness = std::clamp(value, 0, 100); }
int Screen::get_brightness() const { return brightness; }
void Screen::set_sharpness(int value) { sharpness = std::max(0, value); }
int Screen::get_sharpness() const { return sharpness; }
void Screen::set_screen_name(const std::string& name) { screen_name = name; }
std::string Screen::get_screen_name() const { return screen_name; }
void Screen::set_message_text(const std::string& msg) { message_text = msg; }
std::string Screen::get_message_text() const { return message_text; }
std::string Screen::get_active_screen() const { return active_screen; }
int Screen::get_screen_id() const { return screen_id; }

} // namespace msb
