# MSB ATM Banking System (C++ / OOP)

An object-oriented ATM system for **Montana Savings Bank (MSB)**, a regional bank. It was designed through a full software development life cycle and then implemented in modern C++17. The ATM serves three customer tiers, enforces the bank's business rules, and gives branch staff, vendor technicians and database administrators their own secured access. All transactions go through a gateway to a central **Oracle database** (simulated in memory so the project builds and runs standalone).

> Built for **CS 3500 Software Engineering** (Fall 2025). The design is specified in UML (use case, class, static-relationship and communication diagrams), and the code follows that design.

[![CI](https://github.com/niraj244/ATM-Banking-System-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/niraj244/ATM-Banking-System-cpp/actions/workflows/ci.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)
![Tests](https://img.shields.io/badge/tests-52%20passing-brightgreen)
![Sanitizers](https://img.shields.io/badge/ASan%20%2B%20UBSan-clean-brightgreen)
![UML](https://img.shields.io/badge/design-UML-orange)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

---

## Highlights

- **8 core classes** mapped one-to-one from the UML class diagram, with composition, aggregation and association implemented as they are drawn.
- **Inheritance and polymorphism:** `ATM_OS` and `DB_OS` share an abstract `SecureSystem` base class that provides password + MFA login, lockout and role checks. Each subclass supplies its own roles through a pure virtual method.
- **Business rules enforced in code:** customer tiers, the $500 daily limit, $10 increments, overdraft protection, service fees, check holds, transfer restrictions and PIN lockout.
- **Security by design:** masked card numbers, hashed staff credentials, one-time MFA codes that expire, role-based authorization, and an audit log for every action.
- **52 automated tests** covering every business rule, lockout path and role check, run by a dependency-free test harness.
- **Continuous integration** on GitHub Actions: GCC and Clang on Linux and macOS with `-Werror`, AddressSanitizer + UndefinedBehaviorSanitizer, and a CMake/CTest build.
- **Scripted demo** (`main.cpp`) that runs every use case end to end, including the error paths.

---

## Architecture & Class Design

![Class diagram](assets/class-diagram.png)

| Class | Responsibility | Key relationships |
|---|---|---|
| **`ATM`** | The physical machine and the session controller. It coordinates customer transactions and checks key-based cabinet access. | Composes `Screen` and `ATM_OS`; aggregates `Error_Handling`; associated with `DB_Interface` (1–1) and `Activity` (1–0..*) |
| **`ATM_OS`** | Embedded OS. Branch managers run reports and manage users; vendor techs run diagnostics. | Composed by `ATM` (1–1); inherits `SecureSystem`; uses `MFA`, `Error_Handling`, `DB_Interface` |
| **`DB_Interface`** | Gateway to the central Oracle DB: authentication, transaction processing, accounting ledger and activity log. | Associated with `ATM` (1–1) and `Activity` (1–0..*) |
| **`DB_OS`** | Database OS for MSB employees (SYSTEM INTERFACE): view, export and audit logs, and administer DB users. | Inherits `SecureSystem`; uses `MFA` (1–1) |
| **`Screen`** | Touch-screen UI. Only one screen is active at a time, and brightness is limited to 0–100. | Composed by `ATM` (1–1..*) |
| **`MFA`** | Issues 6-digit one-time passcodes that expire after 5 minutes or after one use. | Associated with `ATM_OS` and `DB_OS` (1–1) |
| **`Activity`** | A single transaction or preference change, with amount validation and the service fee. | Many per `ATM`; logged through `DB_Interface`; reports errors to `Error_Handling` |
| **`Error_Handling`** | Central error codes and messages, the retry counter and lock state. | Aggregated by `ATM` (◇, shared and reusable); used by every component |

**Relationship notation used in the code**

| UML | C++ implementation |
|---|---|
| Composition ◆ (`ATM` ◆── `Screen`, `ATM` ◆── `ATM_OS`) | Member objects held by value, so they are created and destroyed with the `ATM` |
| Aggregation ◇ (`ATM` ◇── `Error_Handling`) | A non-owning pointer to a shared object that outlives the `ATM` |
| Association (`ATM` ── `DB_Interface`, `ATM_OS` ── `MFA`, …) | Non-owning pointers injected through constructors |
| Generalization (`SecureSystem` ◁── `ATM_OS`, `DB_OS`) | Public inheritance with a pure virtual `is_valid_level()` |

### Use Case Model

![Use case diagram](assets/use-case-diagram.png)

**Customer use cases:** Authenticate, Withdrawal, Deposit, Transfer, View Balance, ATM Preferences
**Staff use cases:** Logon, Money Management, ATM Reports, ATM O/S (diagnostics), System Interface (DB administration)

<details>
<summary><b>Sample communication diagrams</b> (AUTHENTICATE, TRANSFER)</summary>

![Authenticate communication diagram](assets/communication-authenticate.png)
![Transfer communication diagram](assets/communication-transfer.png)

</details>

---

## Key Features & Business Rules

### Customer tiers

| Capability | MSB Preferred | MSB | Non-MSB |
|---|:---:|:---:|:---:|
| Withdraw from | Checking, Savings, Money Market, Consumer Loan | Checking, Savings, Money Market | Checking, Savings |
| Overdraft protection | ✅ (up to $500) | ❌ | ❌ |
| Deposit cash/check | ✅ | ✅ | ✅ (Checking, Savings) |
| Check hold | None | 3 days | 3 days |
| Transfer between accounts / pay loans | ✅ | ✅ | ❌ |
| ATM Preferences (language, Fast Cash, default account, receipt) | ✅ | ✅ | ❌ |
| Service fee per transaction | — | — | **$3.50** |

### Rules enforced

- **Authentication:** card + PIN. **Three invalid PINs lock the card**, and the customer is told to call the bank.
- **Staff login:** username, password **and MFA one-time code**. Three bad passwords or one invalid or replayed MFA code locks the account.
- **Withdrawals:** **$10 increments only** and a **$500 daily limit** per card. The ATM's cash on hand is also checked.
- **Deposits:** no upper limit. Cash deposits must be in **bills only (no coins)**.
- **Transfers:** MSB customers only. Money can move from Checking, Savings or Money Market to another deposit account, a Consumer Loan or a Mortgage. A transfer is rejected if there are **insufficient funds**, if it would **leave the source account at exactly $0**, or if it would overpay a loan.
- **Receipts:** paper, email, SMS or none, with one line per transaction in the session.
- **Physical access:** `verify_access()` with the service key must succeed before the cash can be refilled or the cabinet serviced, and `secure_access()` locks it again.
- **Role-based access:** BM/ABM can run reports and manage users; VendorTech can only run diagnostics; DB `admin` can manage users and `employee` can read logs.
- **Audit trail:** every login, transaction, lockout and maintenance action goes to the DB activity log and accounting ledger.

---

## Project Structure

```
.
├── src/
│   ├── Types.h / .cpp           # enums, business-rule constants, helpers
│   ├── ATM.h / .cpp             # physical ATM + session controller
│   ├── ATM_OS.h / .cpp          # embedded OS (reports, diagnostics)
│   ├── DB_Interface.h / .cpp    # central DB gateway (simulated Oracle)
│   ├── DB_OS.h / .cpp           # DB administration console
│   ├── SecureSystem.h / .cpp    # abstract base: login + MFA + RBAC
│   ├── Screen.h / .cpp          # touch-screen UI
│   ├── MFA.h / .cpp             # one-time passcodes
│   ├── Activity.h / .cpp        # transaction / preference record
│   ├── Error_Handling.h / .cpp  # error codes, retry + lock state
│   └── main.cpp                 # scripted end-to-end demo
├── tests/
│   ├── test_framework.h         # minimal self-registering test harness
│   ├── test_main.cpp            # runner (captures program output)
│   ├── test_core.cpp            # Types, Screen, Error_Handling, Activity, MFA, DB_Interface
│   ├── test_atm.cpp             # customer flows across all three tiers
│   └── test_security.cpp        # cabinet access, staff login, MFA, RBAC
├── docs/
│   └── ATM_System_Architecture_Spec.pdf
├── assets/                      # UML diagrams used in this README
├── .github/workflows/ci.yml     # build + test matrix, sanitizers, CMake
├── CMakeLists.txt
├── Makefile
└── LICENSE
```

---

## Build & Run

**Requirements:** a C++17 compiler (g++ 8+ or clang 7+).

```bash
# Option 1: one-line g++ build
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 src/*.cpp -o atm
./atm

# Option 2: Makefile (incremental build into ./build)
make           # build the demo
make run       # build + run the demo
make test      # build + run the unit tests
make sanitize  # run the tests under AddressSanitizer + UBSan
make clean     # remove build artifacts

# Option 3: CMake + CTest
cmake -S . -B build-cmake && cmake --build build-cmake
ctest --test-dir build-cmake --output-on-failure
```

### Testing

The test suite (`tests/`) has 52 unit and integration tests. Each test sets up its own ATM, database and customers, so tests don't affect each other and need no external services. Coverage includes:

| Area | Examples |
|---|---|
| Customer rules | $10 increments, $500 daily limit across sessions, overdraft cap for Preferred customers, Non-MSB fees and account restrictions, rejecting deposits with coins, rejecting transfers that would zero an account or overpay a loan |
| Authentication | PIN lockout after 3 attempts, locked cards refusing the correct PIN, session required for every operation |
| Staff security | single-use MFA codes, lockout after a replayed code or 3 bad passwords, role checks for BM / ABM / VendorTech / admin / employee |
| Infrastructure | DB connection required before processing, maintenance mode blocking customers, cash-on-hand limits |

```
$ make test
  PASS  daily_limit_of_500_spans_transactions
  PASS  preferred_overdraft_is_capped_at_500
  PASS  replayed_mfa_code_locks_staff_account
  ...
52 tests, 52 passed, 0 failed
```

The demo runs seven scenarios:

1. **MSB Preferred:** overdraft withdrawal, check deposit with no hold, mortgage payment, saving preferences, Fast Cash
2. **MSB:** rejects amounts not in $10 increments, the daily limit, insufficient-funds transfers and transfers that would zero an account
3. **Non-MSB:** $3.50 fee, transfer blocked, cash deposit with coins rejected
4. **PIN lockout** after three bad attempts
5. **Branch Manager:** cabinet access, cash refill, MFA login, transaction report
6. **Vendor Tech:** the full diagnostics cycle (check, findings, test, fix, RCA report)
7. **DB Admin:** log access and export, user provisioning, rejected MFA replay

<details>
<summary>Sample output</summary>

```
==================================================================
  3. Non-MSB customer - $3.50 service fee, no transfers, bills only
==================================================================
  [WELCOME] Hello! A $3.50 service fee applies to non-MSB transactions.
  [MAIN MENU] Withdraw | Deposit | View Balance
  [FEE] A service fee of $3.50 applies.
  [CONFIRM] Amount $100.00 confirmed.
  [NOTICE] Dispensing $100.00. Please take your cash.
  !! [E403] ACCESS DENIED: TRANSFER is available to MSB customers only
  [DEPOSIT] This ATM only accepts bill denominations, no coins. Please check the amount and try again.
  !! [E100] INVALID AMOUNT: cash deposits accept bills only
  ...
==================================================================
  4. AUTHENTICATE - three invalid PINs lock the card
==================================================================
  !! [E200] INVALID PIN NUMBER (attempt 3 of 3). 3 invalid attempts locks your card.
  [CARD LOCKED] Too many invalid PIN attempts. Your card has been locked.
  !! [E301] Please call the number on the back of your card for support.
```

</details>

---

## Full Design Documentation

📄 **[ATM System Architecture Specification (PDF, 85 pages)](docs/ATM_System_Architecture_Spec.pdf)**

The specification covers all four SDLC phases:

1. **Requirements analysis:** use case diagram and 11 detailed use case descriptions with pre-conditions, dialogs and post-conditions
2. **Specification & design:** class diagrams with attributes, operations and constraints, class descriptions, and static relationships with multiplicities
3. **Dynamic modeling:** communication diagrams with operation and scenario sequences for every use case
4. **Implementation:** a mapping from the UML class diagrams to C++ classes, plus an index and glossary

---

## Design Notes

- **Simulated database.** `DB_Interface` stores customers in memory with the same interface a real Oracle client would need: authenticate, process transaction, log and update accounting. Swapping in a real connector would not affect the rest of the system.
- **Changes from the paper design:** method signatures now take parameters (amounts, accounts, credentials) where the UML used placeholders. `SecureSystem` was added to remove duplicated login logic between `ATM_OS` and `DB_OS`. Setters that could escalate privileges, such as `set_access_level`, were left out on purpose.
- **Demo-grade security.** The hashing and PIN storage are simplified for a self-contained demo. A production system would use salted key-derivation functions and HSM-backed PIN verification.

## Possible Extensions

- Replace the in-memory store with a real database layer behind the `DB_Interface` API, for example SQLite locally or Oracle OCI in production.
- Represent money as integer cents, or a decimal type, instead of `double`.
- Add an interactive terminal UI driven by the same `ATM` controller.
- Make `DB_Interface` thread-safe so several ATMs can share one database instance.

---

## License

The source code is released under the [MIT License](LICENSE).

---

## Author

**Niraj Tamang**, with Team 7 (a 4-person engineering team) for CS 3500 Software Engineering, Fall 2025.
