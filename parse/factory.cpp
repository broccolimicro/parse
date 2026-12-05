#include "factory.h"

namespace parse {

factory::factory() = default;

factory::factory(schema sub, std::any data) : sub(sub), data(data) {
}

factory::~factory() = default;

void factory::register_syntax(tokenizer &tokens) const {
	sub.register_syntax(tokens);
}

void factory::expect(tokenizer &tokens, std::any data) const {
	if (this->data.has_value()) {
		sub.expect(tokens, this->data);
	} else {
		sub.expect(tokens, data);
	}
}

parse::syntax *factory::produce(tokenizer &tokens, std::any data) const {
	if (this->data.has_value()) {
		return sub.produce(tokens, this->data);
	} else {
		return sub.produce(tokens, data);
	}
}

bool factory::is_next(tokenizer &tokens, int i, std::any data) const {
	if (this->data.has_value()) {
		return sub.is_next(tokens, i, this->data);
	} else {
		return sub.is_next(tokens, i, data);
	}
}

bool factory::found(tokenizer &tokens) const {
	return sub.found(tokens);
}

bool factory::empty() const {
	return sub.empty();
}

void registry::register_syntax(tokenizer &tokens) const {
	for (std::string name : getParserIndex()) {
		const parse::factory *parser = getParser(name);
		if (parser != nullptr) {
			parser->register_syntax(tokens);
		}
	}
}

dynamic_factory::dynamic_factory() {
	label = "";
}

dynamic_factory::dynamic_factory(std::string label) {
	this->label = label;
}

dynamic_factory::~dynamic_factory() {
}

void dynamic_factory::register_syntax(tokenizer &tokens) const {
}

void dynamic_factory::expect(tokenizer &tokens, std::any data) const {
	if (not data.has_value()) {
		tokens.internal("parsing registry not loaded", __FILE__, __LINE__);
		return;
	}

	const parse::registry *registry = std::any_cast<const parse::registry*>(data);

	const parse::factory *ref = registry->getParser(label);
	if (ref == nullptr) {
		tokens.error("Parser for '" + label + "' not registered.", __FILE__, __LINE__);
		return;
	}

	ref->expect(tokens, data);
}

parse::syntax *dynamic_factory::produce(tokenizer &tokens, std::any data) const {
	if (not data.has_value()) {
		tokens.internal("parsing registry not loaded", __FILE__, __LINE__);
		return nullptr;
	}

	const parse::registry *registry = std::any_cast<const parse::registry*>(data);

	const parse::factory *ref = registry->getParser(label);
	if (ref == nullptr) {
		tokens.error("Parser for '" + label + "' not registered.", __FILE__, __LINE__);
		return nullptr;
	}

	return ref->produce(tokens, data);
}

bool dynamic_factory::is_next(tokenizer &tokens, int i, std::any data) const {
	if (not data.has_value()) {
		tokens.internal("parsing registry not loaded", __FILE__, __LINE__);
		return false;
	}

	const parse::registry *registry = std::any_cast<const parse::registry*>(data);

	const parse::factory *ref = registry->getParser(label);
	if (ref == nullptr) {
		tokens.error("Parser for '" + label + "' not registered.", __FILE__, __LINE__);
		return false;
	}

	return ref->is_next(tokens, i, data);
}

bool dynamic_factory::found(tokenizer &tokens) const {
	return tokens.found(label);
}

}

