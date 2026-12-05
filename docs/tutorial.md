# Tutorial

This tutorial uses C++20. The repository's `parse` and `common` libraries must be built before linking the examples. See the [reference](reference.md) for the API contracts.

## Parse a name and a number

Start with a grammar that accepts `width = 32` or `width = 32;`. The tokenizer recognizes identifiers, numbers, and symbols. The parser decides which of those tokens belong in each position.

```cpp
#include <parse/parse.h>
#include <parse/default/instance.h>
#include <parse/default/new_line.h>
#include <parse/default/number.h>
#include <parse/default/symbol.h>
#include <parse/default/white_space.h>
#include <iostream>

int main(int argc, char **argv) {
	tokenizer tokens;
	tokens.register_token<parse::instance>();
	tokens.register_token<parse::number>();
	tokens.register_token<parse::symbol>();
	tokens.register_token<parse::white_space>(false);
	tokens.register_token<parse::new_line>(false);
	tokens.insert("settings", argc > 1 ? argv[1] : "width = 32;");

	tokens.increment();
	tokens.expect<parse::instance>();
	if (!tokens.decrement(__FILE__, __LINE__)) {
		return 1;
	}
	auto name = tokens.next();

	tokens.increment();
	tokens.expect("=");
	if (!tokens.decrement(__FILE__, __LINE__)) {
		return 1;
	}
	tokens.next();

	tokens.increment();
	tokens.expect<parse::number>();
	if (!tokens.decrement(__FILE__, __LINE__)) {
		return 1;
	}
	auto value = tokens.next();

	tokens.increment(false);
	tokens.expect(";");
	if (tokens.decrement(__FILE__, __LINE__)) {
		tokens.next();
	}

	if (!tokens.peek(1).empty()) {
		tokens.error("unexpected trailing input", __FILE__, __LINE__, 1);
	}
	if (!tokens.is_clean()) {
		return 1;
	}
	std::cout << name << " = " << value << '\n';
}
```

Save this as `/tmp/parse-setting.cpp` and run these commands from the `parse` directory.

```sh
g++ -std=c++20 -I. -I../common /tmp/parse-setting.cpp -L. -L../common -lparse -lcommon -o /tmp/parse-setting
/tmp/parse-setting 'width = 32'
/tmp/parse-setting 'width = 32;'
/tmp/parse-setting 'width = xyz 32'
```

The first two runs print `width = 32`. The third reports an expected number at `xyz`. Recovery reaches `32`, so the number expectation can still match, but `is_clean()` remains false and the program exits with status 1.

Pass `false` when registering whitespace to discard its tokens while keeping the original text available for diagnostics. Register comments with the same flag if your grammar treats them as trivia. Always register token types before `insert()`, which lexes the entire source immediately.

## Turn a rule into a reusable syntax node

Use a `parse::syntax` subclass when a rule has fields or child nodes that its caller needs. Give the default constructor a stable, unique `debug_name`. Implement a lookahead-only `is_next`, a consuming `parse`, a registration function, and the virtual `to_string` and `clone` methods. Use `syntax_start(this)` and `syntax_end(this)` to record the parsed span.

Here is a small node that recognizes a name followed by an optional index, such as `bus[3]`. Add it above the first example's `main` using the same headers.

```cpp
struct indexed_name : parse::syntax {
	std::string name;
	std::string index;

	indexed_name() { debug_name = "indexed_name"; }

	static bool is_next(tokenizer &tokens, int i, std::any data = {}) {
		return tokens.is_next<parse::instance>(i);
	}

	static void register_syntax(tokenizer &tokens) {
		if (!tokens.syntax_registered<indexed_name>()) {
			tokens.register_syntax<indexed_name>();
			tokens.register_token<parse::instance>();
			tokens.register_token<parse::number>();
			tokens.register_token<parse::symbol>();
		}
	}

	void parse(tokenizer &tokens, std::any data = {}) {
		tokens.syntax_start(this);
		tokens.increment();
		tokens.expect<parse::instance>();
		if (tokens.decrement(__FILE__, __LINE__)) {
			name = tokens.next();

			tokens.increment(false);
			tokens.expect("[");
			if (tokens.decrement(__FILE__, __LINE__)) {
				tokens.next();
				tokens.increment();
				tokens.expect("]");
				tokens.increment();
				tokens.expect<parse::number>();
				if (tokens.decrement(__FILE__, __LINE__)) {
					index = tokens.next();
				}
				if (tokens.decrement(__FILE__, __LINE__)) {
					tokens.next();
				}
			}
		}
		tokens.syntax_end(this);
	}

	std::string to_string(std::string tab = "") const override {
		return index.empty() ? name : name + "[" + index + "]";
	}

	parse::syntax *clone() const override {
		return new indexed_name(*this);
	}
};
```

In `main`, call `indexed_name::register_syntax(tokens)` before insertion. Change the default input to `"bus[3] = 32;"`. Replace the initial identifier expectation with `tokens.expect<indexed_name>()` and replace `auto name = tokens.next();` with the following code.

```cpp
indexed_name field;
field.parse(tokens);
auto name = field.to_string();
```

The parent selects the node with `decrement`. The child consumes its own first token. Inside the child, the closing bracket is pushed before the number because the expectation stack is last-in, first-out. A single-token node can instead use `parse::wrapper<T>` from `<parse/wrapper.h>`. The wrapper stores the lexeme in `value`.

## Parse a delimited list

Extend the indexed-name rule to parse a list such as `{bus[3], width, height}`. The parent owns the braces and commas. Each child consumes one indexed name and leaves the separator or closing brace for the parent.

Add this function below `indexed_name`. It assumes the caller has registered the rule and inserted the source.

```cpp
std::vector<indexed_name> parse_fields(tokenizer &tokens) {
	std::vector<indexed_name> fields;

	tokens.increment();
	tokens.expect("{");
	if (!tokens.decrement(__FILE__, __LINE__)) {
		return fields;
	}
	tokens.next();

	tokens.increment();
	tokens.expect("}");

	do {
		tokens.increment();
		tokens.expect<indexed_name>();
		if (!tokens.decrement(__FILE__, __LINE__)) {
			break;
		}

		indexed_name field;
		field.parse(tokens);
		fields.push_back(field);

		tokens.increment(false);
		tokens.expect(",");
		if (!tokens.decrement(__FILE__, __LINE__)) {
			break;
		}
		tokens.next();
	} while (true);

	if (tokens.decrement(__FILE__, __LINE__)) {
		tokens.next();
	}
	return fields;
}
```

Call `parse_fields(tokens)` after inserting `"{bus[3], width, height}"`. With clean diagnostics and no trailing input, it returns three nodes. This grammar requires at least one field and a field after each comma. The optional comma expectation returns false at the closing brace. The enclosing brace expectation then matches it. Required matches can recover after skipping tokens, so check `is_clean()` before using the returned fields.

## Choose between alternatives and add nesting

Put alternatives for one position on the same expectation level. For example, to accept `default` in place of a numeric setting value, put `tokens.expect("default")` beside `tokens.expect<parse::number>()`. After a successful `decrement`, read `tokens.found("default")` before calling another rule, then consume the selected token. An exact lexeme takes priority over a token type on the same level.

For alternatives that both begin with an identifier, use bounded lookahead if the next token distinguishes them. A rule for `name = value` can check `tokens.is_next("=", i + 1)`, while a rule for `name { ... }` can check for `{` at that offset. If the alternatives share a longer prefix, consume it in one rule and branch when the inputs diverge.

To allow nested lists, give the brace-delimited list its own syntax node with an `is_next` predicate that checks for `{`. In the item expectation, offer that node alongside `indexed_name`. A matched list node recursively parses its own braces. Register each syntax type before registering its dependencies so a recursive registration call can detect that the type is already registered.

The same structure handles precedence. For arithmetic with `+` and `*`, let a sum rule parse a product followed by optional `+` and another product, repeating as needed. Each product similarly parses atoms separated by optional `*`. A parenthesized atom can invoke the sum rule after consuming `(` and then consume its own `)`. Each layer consumes the operators it owns.

## Call a rule through a factory

Use a factory when the caller selects a rule without knowing its concrete C++ type. A schema exposes the rule's registration and lookahead callbacks and constructs a syntax node on demand.

Add `<parse/factory.h>` and `<memory>` to the indexed-name example, then replace its `main` with this one.

```cpp
int main() {
	parse::factory parser(parse::schema::from<indexed_name>());
	tokenizer tokens;
	parser.register_syntax(tokens);
	tokens.insert("field", "bus[3]");

	tokens.increment();
	parser.expect(tokens);
	if (!tokens.decrement(__FILE__, __LINE__)) {
		return 1;
	}

	std::unique_ptr<parse::syntax> field(parser.produce(tokens));
	if (!field || !field->valid || !tokens.is_clean() || !tokens.peek(1).empty()) {
		return 1;
	}
	std::cout << field->to_string() << '\n';
}
```

The program prints `bus[3]`. The factory uses the same `indexed_name` rule as the typed example. The caller owns the node returned by `produce`. If lookahead and parsing need a shared setting, store its value in the factory's `std::any` or pass the same context to `expect` and `produce`. For selection by name at runtime, see [schemas, factories, and registries](reference.md#schemas-factories-and-registries).
