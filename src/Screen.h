// Screen.h — the ATM touch-screen display (UML: composed by ATM, 1..*).
// Constraints: brightness 0..100; only one screen is active at a time.
#pragma once

#include "Types.h"

#include <string>

namespace msb {

class ATM;

class Screen {
    friend class ATM; // only the owning ATM may capture raw card / PIN input

public:
    // Session & navigation
    void display_logon_screen();
    void display_main_menu(UserType type);
    void another_transaction();
    void cancel_session();
    void terminate_session();
    void transaction_complete();
    void receipt_options();
    void forget_PW();
    void lock_user();
    void message(const std::string& text);

    // Customer tier banners
    void preferred_cust();
    void msb_cust();
    void non_msb_cust();

    // Withdrawal
    void display_menu_withdraw();

    // Deposit
    void deposit_selected();
    void deposit_method(DepositMethod method);
    void no_hold();
    void hold();
    void no_coins();
    void service_fee(double fee);

    // Transfer
    void transfer_selected();
    void display_menu_transfer(AccountType from, AccountType to, double amount);
    void from_balance(double balance);
    void select_amount();
    void confirm_transfer();

    // Shared confirmation
    void confirm_amount(double amount);

    // View balance
    void display_view_menu();
    void display_amount(AccountType account, double balance);

    // Preferences
    void display_preferences_menu();

    // Getters / setters
    void        set_coordinate(int x, int y);
    int         get_x_coordinate() const;
    int         get_y_coordinate() const;
    void        set_color(unsigned hex);
    unsigned    get_color() const;
    void        set_brightness(int value); // clamped to 0..100
    int         get_brightness() const;
    void        set_sharpness(int value);
    int         get_sharpness() const;
    void        set_screen_name(const std::string& name);
    std::string get_screen_name() const;
    void        set_message_text(const std::string& msg);
    std::string get_message_text() const;
    std::string get_active_screen() const;
    int         get_screen_id() const;

private:
    void capture_debit_card_info_PIN(const std::string& card, const std::string& pin);
    void render(const std::string& screen, const std::string& text);

    int         x_coordinate = 0;
    int         y_coordinate = 0;
    unsigned    color        = 0x1F4E79; // MSB navy
    int         brightness   = 80;       // 0..100
    int         sharpness    = 50;
    int         screen_id    = 0;        // increments on every render
    std::string screen_name  = "MSB ATM";
    std::string message_text;
    std::string active_screen;           // only one active screen at a time
};

} // namespace msb
