# Reference

The core library implements eager tokenization and handwritten recursive-descent parsing with diagnostic recovery. Start with the [tutorial](tutorial.md) for a complete driver.

## Headers and types

| Header | Public types |
| --- | --- |
| `<parse/parse.h>` | Umbrella for `token`, `segment`, `tokenizer`, `parse::syntax`, and `parse::schema` |
| `<parse/factory.h>` | `parse::factory`, `parse::registry`, and `parse::dynamic_factory` |
| `<parse/wrapper.h>` | `parse::wrapper<T>`. Include `<parse/parse.h>` first. |
| `<parse/default/*.h>` | Individual built-in lexer types in namespace `parse` |

`tokenizer`, `segment`, and `token` are in the global namespace. Application grammar nodes generally live in their own namespace.

## Tokenization

Construct a tokenizer, register all required tokens, then call `insert(name, contents, data)`. The tokenizer stores a named copy of the source, strips carriage returns, indexes lines, and tokenizes the source immediately. The active token cursor starts before the first token. The optional `std::any` value goes to lexer predicates and consumers for that insertion. Pass syntax context separately when parsing.

`register_token<T>(keep)` associates a token type with the label `[debug_name]` and assigns it a numeric ID for this tokenizer. `keep` defaults to true. With false, the lexer still consumes matching characters but leaves the token out of the stream. The first registration of a name controls its callbacks, ID, and keep flag. This matters when composing grammars with different newline policies. `token_registered<T>()` tests registration and `token_type<T>()` requires it.

| Built-in type | Recognition |
| --- | --- |
| `instance` | ASCII letter or underscore, followed by ASCII letters, digits, or underscores |
| `number` | Starts with a digit. Recognizes decimal integers, decimal fractions and exponents, and the lowercase prefixes `0x`, `0o`, and `0b`. A leading sign is a separate symbol. Validate and convert the lexeme in the grammar. |
| `symbol` | Punctuation, with a fixed list of multi-character forms such as `->`, `:=`, `..`, `[]`, and `<<=`. Inspect [symbol.cpp](../parse/default/symbol.cpp) for the exact list. |
| `text` | Double-quoted source text with backslash escape handling for locating the closing quote. The lexeme includes the quotes and escapes. |
| `white_space`, `new_line` | Runs of spaces and tabs, and individual line feeds, respectively |
| `line_comment`, `block_comment` | `//` up to the line feed, and `/* ... */` through the first closing delimiter |

Discard whitespace and line-comment tokens for ordinary parsing. Their current consumers omit the final character from the stored lexeme when kept. For source-preserving tools, use the segment buffer or supply token types that retain the full trivia span.

### Custom token types

Provide a default-constructed `debug_name` and two static callbacks with these signatures.

```cpp
static bool is_next(tokenizer &tokens, int i, std::any data);
static token consume(tokenizer &tokens, std::any data);
```

The lexer calls `is_next` with `i == 1`. Use `peek_char(i)` and further offsets without moving the cursor. In `consume`, record `tokens.offset + 1` as the start, take at least one character with `next_char()`, and use `tokens.offset + 1` as the exclusive end. Return `token(start, end, tokens.token_type<T>())` for a custom token type `T`. Character reads outside the source return `'\0'`. Use `token_error` to report a malformed lexeme.

The dispatcher checks all registered lexer predicates at each character. Each position must match a single predicate. Combine overlapping spellings into a single lexer, as `symbol` does for punctuation, or make their predicates disjoint. Multiple matches report an internal error and the tokenizer consumes using the last matching registry entry. With no match, it reports a stray character and advances one character.

## Token cursor and expectations

| Operation | Behavior |
| --- | --- |
| `peek(i)`, `peek_type(i)` | Read the lexeme or bracketed token label at a relative offset. Use `i = 1` for the next token. An empty result marks the end of available input for forward lookahead. |
| `curr()`, `curr_type()`, `next()` | Read the current lexeme or label, or advance and return the next lexeme. Use `peek(1)` to check for end of input without moving past the last token. |
| `is_next("text", i)` | Compare the lexeme at offset `i`. The default offset is 1. |
| `is_next<T>(i)` | Compare the lexer type at offset `i`. For a grammar node use `T::is_next(tokens, i, data)`. |
| `increment(required = true)` | Push an empty expectation level. |
| `expect("text")`, `expect<T>(data)` | Add an alternative to the current level. Strings can also name registered types in their bracketed form. The vector overload adds several alternatives. |
| `decrement(__FILE__, __LINE__)` | Resolve and pop the current level. A successful match leaves the selected token for the caller or child parser to consume. |
| `found("text")`, `found<T>()` | Inspect the last `decrement` selection. Read it before another expectation is resolved. |
| `drop()` | Remove the most recent level without checking input. |

Push one level per position in a sequence, in reverse order if preparing several positions in advance. Put mutually exclusive alternatives on the same level. Balance every push with a `decrement` or `drop`, even along error paths. The overloads that accept a `tokenizer::level` insert before or add alternatives to a specified level. The handle is a vector iterator and can be invalidated by changes to the stack.

At a given level the matcher tries exact lexemes first, then matching lexer labels and registered syntax predicates. Within the chosen tier, more than one match reports an ambiguous grammar. The search starts with the innermost level and checks enclosing levels until a match is found. An optional inner level returns false if the match belongs to an enclosing level or if nothing matches. This leaves the input in place for the caller. A required inner level reports an error on a miss and scans forward for a matching expectation at that level. It can skip tokens the caller would otherwise use. If it reaches end of input without recovering, it restores the previous token cursor. Always inspect the tokenizer's diagnostics even when a required level eventually succeeds.

`expected(offset)` runs the matcher and returns a pair of zero-based level and alternative indices, or `{-1, -1}`. `expected(label)` searches for a registered expectation by its stored string without matching input. `number_expected(level)` counts entries from that level through the top.

## Syntax nodes

| Member | Contract |
| --- | --- |
| `debug_name` | Stable name set by the default constructor. Keep names distinct across registered lexer and syntax types. |
| `is_next(tokenizer &, int, std::any)` | Static lookahead callback used by `register_syntax<T>()`. Honor the supplied token offset and leave the cursor and stack in place. |
| `parse(tokenizer &, std::any)` | Consuming entry point used by `schema::from<T>()`. Ordinary typed callers can also use grammar-specific constructors and parse signatures. |
| `register_syntax(tokenizer &)` | Grammar-defined static function that registers the node and all required tokens and child productions. Use a `syntax_registered<T>()` guard and register the node before registering recursive dependencies. |
| `syntax_start(this)`, `syntax_end(this)` | Record the active segment name, next token index at entry, and current token index at exit. For a node contained in one segment, `start` and `end` are inclusive token indices. `syntax_end` sets `valid` when a start index was recorded. |
| `to_string(tab)`, `clone()` | Virtual formatting and copying. The node controls formatting and whether it copies child nodes and source metadata. A clone returned as a raw pointer belongs to the caller. `cloneShared()` wraps that pointer in a shared pointer. |
| `is_a<T>()`, `get<T>()` | Test the debug name, then access the concrete node. `get<T>()` performs an unchecked cast. |

`valid` is span bookkeeping. Check `is_clean()` to detect lexer or parser errors and check `peek(1).empty()` when the entry point must consume all input. `parse::wrapper<T>` adapts a registered lexer token to a syntax node that holds its spelling in `value`.

## Schemas, factories, and registries

- `parse::schema::from<T>()` supplies the bracketed label and three callbacks for a default-constructible syntax type. It uses `T::register_syntax` for setup, `T::is_next` for lookahead, and allocates `T` and calls its `parse` for production. `schema::expect` and `schema::found` operate on its label. Check `empty()` before using an unconfigured schema.
- `parse::factory(schema, data)` bundles that schema with an optional context. Stored data, when present, replaces per-call data for `expect`, `is_next`, and `produce`. Use the same effective context for recognition and production. Own the returned `syntax *` with a smart pointer where practical.
- Implement `parse::registry::getParser(lang)` and `getParserIndex()` to expose named factories. Calling `registry.register_syntax(tokens)` registers each factory in the index that resolves to a non-null pointer. Reconcile lexer policies before registering several grammars on one tokenizer.
- `parse::dynamic_factory(label)` looks up a factory through a `std::any` holding exactly a `const parse::registry *`. Keep that pointer non-null and its target alive throughout parsing. Cast a derived registry pointer to the base pointer before storing it in `std::any`. An empty context or missing key produces a diagnostic. A mismatched stored type can throw `std::bad_any_cast`. Its registration function does nothing, so register the registry's concrete factories up front. Its `found` compares the constructor label directly with the last matched label. If the registry key differs from that label, use the resolved factory's `found` to check the match.

## Segments and source positions

`insert` places the new segment immediately after the active one and makes the new segment active. Use distinct names when you need to locate a segment later. `next()` traverses segments in stored order, using their cursors. Literal matching in `expected(offset)` reads from the active segment, while typed lookahead can search later segments. For independent files or recursive imports, use a separate tokenizer per file when you need reliable return to the enclosing file's cursor.

`segment_loading(name)` checks the active segment and those before it. `segment_loaded(name)` checks those after it. These are positional checks. The caller supplies file contents and decides how to resolve paths, detect import cycles, and resume the enclosing parse.

Use `push()` and `pop()` to save and restore the active segment index and per-segment token cursors on an existing segment layout. These methods leave the expectation stack, diagnostics, character cursor, and segments alone. For named locations, `save(key, node)` records a valid node's segment name and start index and returns false for a duplicate key. `load(key)` or `load(node)` positions the cursor **on** the start token, so read it with `curr()`. `erase(key)` removes a bookmark.

A `segment` stores the source buffer, line starts, and tokens. Its helpers translate between character, token, and zero-based line indices or retrieve a token or line. `absolute_location(segmentIndex, characterIndex, ...)` formats a source location. `relative_location(tokenOffset, characterOffset, ...)` resolves a location from the current token. Both accept optional outputs for the source line and caret indentation.

## Diagnostics and reuse

Use `error`, `warning`, `note`, `internal`, or `log` while parsing. Pass `__FILE__` and `__LINE__` for the C++ call site and use a token offset of 1 to point at the pending input. The `token_*` variants use the character cursor during lexing. Diagnostics use the named buffer and source location. `tokenizer(false)` disables updates to the shared `common` diagnostic counters while retaining local counters and diagnostic output. Log output depends on the shared verbosity setting.

`is_clean()` checks `num_errors` and `num_internal`. Warnings and notes have separate counters. Use `reset()` to clear source segments, cursors, expectation levels, saved positions, and local counters while keeping the registered grammar. Call `found` only after resolving an expectation.
