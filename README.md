# In-Memory Key-Value Database

A terminal-based, in-memory key-value store (a lightweight, single-process
analog of Redis) written in modern C++17. Supports full CRUD — Create, Read,
Update, Delete — on string payloads, with strict exception handling and
average-case O(1) operations.

## Project Structure

```
kv_database/
├── CMakeLists.txt              # Builds kvdb_lib, kvdb, and database_test_suite
├── include/
│   └── key_value_store.hpp     # kvdb::KeyValueStore + exception types (I/O-free)
├── src/
│   ├── key_value_store.cpp     # KeyValueStore implementation (I/O-free, testable)
│   └── main.cpp                # Interactive REPL: command parsing + printing only
├── tests/
│   └── test_key_value_store.cpp # Day 19: GoogleTest suite (26 tests)
├── .gitignore
└── README.md
```

**Day 19 refactor:** the CRUD logic that used to live inline in `main.cpp`
(Week 3) was extracted into its own library, `kvdb_lib`
(`include/key_value_store.hpp` + `src/key_value_store.cpp`), which does
**no I/O of its own** — no `std::cout`, no `std::cin`. `main.cpp` links
against `kvdb_lib` and is now just the REPL: parsing commands and printing
results. `database_test_suite` links against the *same* `kvdb_lib` and
exercises it directly with GoogleTest assertions — no console output
involved anywhere in the test suite, satisfying the "Manual Debug Ban" on
`std::cout`-based verification.

## How It Works

The application is a simple REPL (read-eval-print loop) built around one
class, `KeyValueStore`, which wraps a single STL container and exposes
`create`, `read`, `update`, `remove`, `listAll`, and `count`.

At the prompt, the user types one command per line:

```
kvdb> CREATE username fiza_ahmed
OK: created 'username'
kvdb> CREATE bio A C++ systems engineering student building fast in-memory stores.
OK: created 'bio'
kvdb> READ username
fiza_ahmed
kvdb> UPDATE bio Refactoring quadratic algorithms into linear ones, one day at a time.
OK: updated 'bio'
kvdb> LIST
--- 2 record(s) ---
  bio -> Refactoring quadratic algorithms into linear ones, one day at a...
  username -> fiza_ahmed
kvdb> DELETE username
OK: deleted 'username'
kvdb> READ username
ERROR: Key not found: 'username'
kvdb> EXIT
Goodbye.
```

Commands: `CREATE <key> <value...>`, `READ <key>`, `UPDATE <key> <value...>`,
`DELETE <key>`, `LIST`, `COUNT`, `HELP`, `EXIT` / `QUIT`. `CREATE` and
`UPDATE` take the rest of the line as the value, so payloads can contain
spaces and be arbitrarily long (massive text blobs are fine — they're just
`std::string`s living on the heap).

## STL Container Choice: `std::unordered_map` over `std::map`

The primary store is:

```cpp
std::unordered_map<std::string, std::string> store_;
```

**Why `unordered_map` and not `map`:**

| | `std::unordered_map` | `std::map` |
|---|---|---|
| Underlying structure | Hash table | Red-black tree (sorted) |
| Average lookup / insert / erase | **O(1)** | O(log N) |
| Worst case (hash collisions) | O(N) | O(log N) |
| Iteration order | Unspecified / hash order | Always sorted by key |

A key-value database's defining use case is "give me the value for this
exact key, right now" — there is no requirement anywhere in the CRUD
contract for keys to come back in sorted order. Since `unordered_map`
gives average-case O(1) for exactly the operations this app performs most
(`CREATE`, `READ`, `UPDATE`, `DELETE` are all single-key hash lookups), it
is the strictly better fit. Paying `std::map`'s O(log N) tax on every
single operation just to get an ordering nobody asked for would be the
same category of mistake as Thursday's nested-loop correlator: doing more
work than the problem requires.

The **one** place sorted order is actually useful is the human-facing
`LIST` command. Rather than pay the ordering cost on every write by making
`std::map` the primary store, the app pays it once, only when `LIST` is
called, by copying the current keys into a temporary `std::map` just for
that O(N log N) sort-and-print. This keeps the hot path (single-record
CRUD) at O(1) and isolates the O(N log N) cost to the one operation that
actually needs it.

## Time Complexity of Major Operations

| Operation | Average Case | Worst Case | Notes |
|---|---|---|---|
| `CREATE` | O(1) | O(N) | One `find` + one insert; worst case is a full hash-bucket collision chain |
| `READ` | O(1) | O(N) | Single `unordered_map::find` |
| `UPDATE` | O(1) | O(N) | Single `find`, then in-place assignment (no re-hash) |
| `DELETE` | O(1) | O(N) | Single `unordered_map::erase(key)` |
| `LIST` | O(N log N) | O(N log N) | Copies all N entries into a `std::map` to sort them for display |
| `COUNT` | O(1) | O(1) | `unordered_map::size()` is tracked, not computed |

## Memory Management & Reallocation Avoidance

- The constructor calls `store_.reserve(1024)` up front so the hash table
  doesn't have to repeatedly rehash and reallocate its bucket array as
  records are added — the same "Reallocation Penalty" lesson from
  Thursday's `.push_back()`-without-`.reserve()` audit applies just as
  much to hash maps as to `std::vector`.
- No raw `new`/`delete`, no manual pointers to the stored data — every
  value is owned outright by a `std::string` inside the map, so there is
  nothing to leak. Verified with:

  ```
  valgrind --leak-check=full ./kvdb
  valgrind --leak-check=full --show-leak-kinds=all ./database_test_suite
  ```

  Result (both): `All heap blocks were freed -- no leaks are possible`,
  `0 errors from 0 contexts`.

## Exception Handling

All fallible operations throw typed exceptions, each mapped onto a specific
standard exception category rather than a generic one — this is what makes
`EXPECT_THROW(..., std::invalid_argument)` / `EXPECT_THROW(..., std::out_of_range)`
possible in the Day 19 test suite (see below) instead of only being able to
assert "some exception was thrown":

- `KeyNotFoundException : public std::out_of_range` — thrown by
  `read`/`update`/`remove` when the key legitimately doesn't exist. Mirrors
  the convention `std::map::at()` itself uses for a missing key.
- `DuplicateKeyException : public std::invalid_argument` — thrown by
  `create` if the key already exists (use `update` instead — this keeps
  create/update semantics unambiguous). The caller supplied a bad
  argument (a key that can't legally be CREATE-d again), which is exactly
  what `std::invalid_argument` means.
- `EmptyKeyException : public std::invalid_argument` — thrown by `create`
  if the key is blank.
- `InvalidCommandException : public std::invalid_argument` (REPL-layer
  only, defined in `main.cpp`, not part of `kvdb_lib`) — thrown for
  malformed or unrecognized commands typed at the prompt.

The REPL's main loop wraps each command dispatch in a single
`try { ... } catch (const std::exception& ex)` block, so any error is
reported to the user (`ERROR: <message>`) and the program keeps running
instead of crashing — one bad command never takes down the whole session.

## Day 19: GoogleTest Unit Test Scaffold

### How GoogleTest Was Integrated

`CMakeLists.txt` pulls GoogleTest via `FetchContent`, the same pattern
already used for Pybind11 in the Week 4 Pybind11 project:

```cmake
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(database_test_suite tests/test_key_value_store.cpp)
target_link_libraries(database_test_suite PRIVATE kvdb_lib GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(database_test_suite)
```

`gtest_main` supplies `main()` for the test binary, so
`test_key_value_store.cpp` contains nothing but `TEST_F` blocks — no
hand-written test runner. `gtest_discover_tests()` (from CMake's bundled
`GoogleTest` module) runs the compiled test binary once at build time to
enumerate every individual `TEST_F` and registers each one as its own
`ctest` entry, so `ctest --output-on-failure` reports pass/fail
per-test, not just pass/fail for the whole binary.

### Testing Strategy

Every `TEST_F` uses the `KeyValueStoreTest` fixture, whose `SetUp()`
constructs a fresh, empty `kvdb::KeyValueStore` before each test — so no
test can observe state left behind by another, and tests can run in any
order (or in parallel) with identical results. The 26 tests are grouped
by the categories the Daily Drop specifically calls for:

| Category | Representative tests |
|---|---|
| Successful insertion | `CreateInsertsRetrievableRecord`, `CreateIncreasesCount` |
| Key collisions | `CreateDuplicateKeyThrowsInvalidArgument`, `CreateDuplicateKeyDoesNotOverwriteOriginalValue`, `KeysAreCaseSensitive` |
| Deletion | `RemoveDeletesExistingRecord`, `RemoveOnlyAffectsTargetedKey`, `RemoveThenRecreateSameKeySucceeds` |
| Lookup | `ReadReturnsCorrectValueForExistingKey`, `ReadOnEmptyStoreThrowsOutOfRange` |
| Boundary / edge cases | `HandlesVeryLongValuePayload` (100,000-char value), `HandlesManyKeysWithoutCollisionOrDataLoss` (5,000 keys), `HandlesValueThatLooksLikeAnotherCommand` |
| Exception testing | Every `*ThrowsInvalidArgument` / `*ThrowsOutOfRange` test — 8 in total |

### Purpose of Each Major Test (highlights)

- **`CreateDuplicateKeyDoesNotOverwriteOriginalValue`**: doesn't just check
  that `create()` throws on a collision — it also confirms the *original*
  value survived untouched, proving the rejected write had zero side
  effects rather than partially applying before failing.
- **`RemoveThenRecreateSameKeySucceeds`**: confirms a deleted key is
  genuinely free again, not permanently "poisoned" — i.e. the collision
  check is based on current membership, not history.
- **`HandlesManyKeysWithoutCollisionOrDataLoss`**: inserts 5,000 keys and
  spot-checks values at the start, middle, and end of that range — a
  cheap proxy for confidence that the underlying hash table handles
  growth/rehashing correctly at moderate scale, without the runtime cost
  of testing millions of keys in a unit test.
- **`HandlesValueThatLooksLikeAnotherCommand`**: stores a value string
  that looks like a command (`"DELETE everything FROM users"`) and
  confirms it round-trips as inert data. This also documents the
  separation of concerns: `kvdb_lib` has no command parser at all — only
  `main.cpp`'s REPL does — so there is no possibility of stored data being
  misinterpreted as a command.
- **Exception-type tests** (`ReadOnMissingKeyThrowsOutOfRange`,
  `CreateWithEmptyKeyThrowsInvalidArgument`, etc.): assert the *specific*
  standard exception category, not just "throws something" — this is what
  lets a future caller (a Pybind11 wrapper, for instance) reliably
  distinguish "bad input" (`std::invalid_argument`) from "valid input,
  but that record doesn't exist" (`std::out_of_range`) and map each to a
  different Python exception if desired.

### Build & Run

```
mkdir build
cd build
cmake ..
make
ctest --output-on-failure
```

### Observations & Conclusions

- **26/26 tests pass** (`100% tests passed, 0 tests failed out of 26`).
- Running `database_test_suite` directly under
  `valgrind --leak-check=full --show-leak-kinds=all` reports
  `All heap blocks were freed -- no leaks are possible` and
  `ERROR SUMMARY: 0 errors from 0 contexts` — satisfying the Day 19
  zero-tolerance Valgrind policy on the test binary itself, not just the
  interactive `kvdb` executable.
- Splitting the logic out of `main.cpp` had a side benefit beyond
  testability: it enforces a real separation of concerns. `kvdb_lib` can't
  accidentally depend on `std::cout`/`std::cin` (it doesn't include
  `<iostream>` at all), and `main.cpp` can't accidentally bypass the
  library's validation, because the REPL has no access to `store_`
  directly — only through the public `create`/`read`/`update`/`remove`
  interface, the exact same interface the tests exercise.
- Mapping exceptions onto `std::invalid_argument` / `std::out_of_range`
  specifically (rather than a single generic `std::runtime_error`, as in
  the original Week 3 version) makes the test suite meaningfully stricter:
  a future regression that changed `read()` to throw the *wrong kind* of
  exception (say, `std::logic_error`) would now fail `EXPECT_THROW(...,
  std::out_of_range)` even though "an exception was thrown" would still
  technically be true.

## Assumptions & Additional Features

- Keys and values are treated as arbitrary strings; no type system beyond this.
- `CREATE` refuses to overwrite an existing key (must `UPDATE` instead) —
  an intentional design choice to make accidental data loss harder.
- `LIST` truncates very long values to 60 characters in the terminal
  display (and reports the true length) purely for readability; the full
  value is untouched in the store and is returned in full by `READ`. This
  truncation lives in `main.cpp` only — `kvdb_lib::listAll()` always
  returns full, untruncated values, since truncation is a *display*
  concern, not a data concern.
- Input is read a full line at a time via `std::getline`, so values may
  contain spaces, punctuation, and are only limited by available memory.

## Build Instructions

```
mkdir build
cd build
cmake ..
make
./kvdb
```

This builds three targets: `kvdb_lib` (static library), `kvdb` (the
interactive REPL), and `database_test_suite` (the Day 19 GoogleTest
suite). Run the tests with `ctest --output-on-failure` from inside
`build/`, or run `./database_test_suite` directly for GoogleTest's own
verbose per-test output.

Everything compiles cleanly under `-Wall -Wextra -Werror` (enforced in
`CMakeLists.txt`) and has been verified leak-free — both `kvdb` and
`database_test_suite` — under `valgrind --leak-check=full`.
