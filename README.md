# Library Management System

A command-line library management application written in C++17. It stores its data in SQLite and fetches book details from the Google Books API by ISBN.

## Features

- Add books by ISBN; title, author and category come from the Google Books API
- Adding an ISBN that already exists increases its stock
- Add, remove and list members
- Borrow and return books, with a 14-day loan period
- Automatic penalty for late returns, charged per started day
- Pay and list penalties
- Data persists between runs in a local SQLite database

### Business rules

- A member can have only one borrowed book at a time
- A member with an unpaid penalty cannot borrow
- A book that is currently borrowed or has unpaid penalties cannot be removed
- A member with a borrowed book or unpaid penalties cannot be removed
- Removing a book or member also deletes its past borrow and penalty records

## Technologies

| Technology | Used for |
|---|---|
| C++17 | Application code |
| SQLite3 (C API) | Persistent storage |
| libcurl | HTTP requests |
| nlohmann/json | Parsing API responses |
| Google Books API | Book details |
| Git | Version control, feature branches |

## Architecture

```
main.cpp                Menu and user input
   |
Library                 Business rules and transactions
   |
   |-- BookRepository
   |-- MemberRepository
   |-- BorrowRepository
   |-- PenaltyRepository
   |        |
   |     Database       SQLite connection and table creation
   |
   |-- BookApiClient    Google Books API requests and JSON parsing
```

`Book`, `Member`, `BorrowRecord` and `PenaltyRecord` are the data classes passed between the layers. `TimeUtils` converts between dates and text.

### Database tables

- **Books**: `isbn` (primary key), `title`, `author`, `category`, `stock`
- **Members**: `id` (primary key), `name`, `number`, `mail`
- **BorrowRecords**: `recordID` (primary key), `memberID`, `isbn`, `borrowDate`, `dueDate`, `returnDate`
- **Fines**: `recordID` (primary key, references BorrowRecords), `penaltyAmount`, `createdAt`, `paidAt`

## Techniques

- **Repository pattern:** SQL queries are kept separate from business rules
- **Dependency injection:** repositories share one `Database` connection, passed by reference
- **RAII:** the `Database` destructor closes the connection; copying is disabled
- **Transactions:** borrowing, returning and removing either complete fully or roll back
- **Prepared statements:** all values are bound as parameters, which prevents SQL injection
- **Foreign keys:** enforced by SQLite, with records deleted in dependency order
- **Atomic stock update:** the stock check and decrease happen in a single SQL statement
- **`std::optional`:** represents missing results, unreturned books and unpaid penalties
- **`[[nodiscard]]`:** warns when an important return value is ignored
- **Retry:** API requests are tried up to 3 times on HTTP 429, 500 and 503
- **Pagination:** lists are read with `LIMIT` and `OFFSET`
- **`std::chrono`:** due dates and late days

## Build and run

Requirements: a C++17 compiler, SQLite3, libcurl and nlohmann/json.

Adding new books needs a Google Books API key. Set it first:

```bash
export GOOGLE_BOOKS_API_KEY="your_key"
```

Then build and run from the project root.

On macOS:

```bash
brew install nlohmann-json
clang++ -std=c++17 source/*.cpp -I$(brew --prefix)/include -lsqlite3 -lcurl -o library && ./library
```

On Debian or Ubuntu:

```bash
sudo apt install g++ libsqlite3-dev libcurl4-openssl-dev nlohmann-json3-dev
g++ -std=c++17 source/*.cpp -lsqlite3 -lcurl -o library && ./library
```

After the first build, `./library` is enough to start the program again.

The other menu options work without a key. Data is saved to `main.db` in the directory the program is run from.

## Known limitations

- No automated tests
- API requests have no timeout
- Dates are stored in local time without a time zone, so they can shift by an hour where daylight saving time applies

## AI usage

The interactive menu in `main.cpp` was written with AI (Claude). All other source files, including the architecture, database layer, business rules and API client, were written by hand. This README was also drafted with AI.

## Status

This was a learning project and is no longer actively developed.