# In-Memory Key-Value Database

A terminal-based, in-memory key-value store (a lightweight, single-process
analog of Redis) written in modern C++17. Supports full CRUD — Create, Read,
Update, Delete — on string payloads, with strict exception handling and
average-case O(1) operations.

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
  ```

  Result: `All heap blocks were freed -- no leaks are possible`, `0 errors
  from 0 contexts`.

## Exception Handling

All fallible operations throw typed exceptions derived from
`std::runtime_error` (which itself derives from `std::exception`):

- `KeyNotFoundException` — thrown by `READ`/`UPDATE`/`DELETE` on a missing key.
- `DuplicateKeyException` — thrown by `CREATE` if the key already exists
  (use `UPDATE` instead — this keeps create/update semantics unambiguous).
- `EmptyKeyException` — thrown if a key is blank.
- `InvalidCommandException` — thrown for malformed or unrecognized commands.

The REPL's main loop wraps each command dispatch in a single
`try { ... } catch (const std::exception& ex)` block, so any error is
reported to the user (`ERROR: <message>`) and the program keeps running
instead of crashing — one bad command never takes down the whole session.

## Assumptions & Additional Features

- Keys and values are treated as arbitrary strings; no type system beyond that.
- `CREATE` refuses to overwrite an existing key (must `UPDATE` instead) —
  an intentional design choice to make accidental data loss harder.
- `LIST` truncates very long values to 60 characters in the terminal
  display (and reports the true length) purely for readability; the full
  value is untouched in the store and is returned in full by `READ`.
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

Compiles cleanly under `-Wall -Wextra -Werror` (enforced in
`CMakeLists.txt`) and has been verified leak-free under
`valgrind --leak-check=full`.
