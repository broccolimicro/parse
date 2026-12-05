/*
 * text.cpp
 *
 *  Created on: Oct 16, 2014
 *      Author: nbingham
 */

#include "text.h"

namespace parse
{
text::text()
{
	debug_name = "text";
}

text::~text()
{

}

token text::consume(tokenizer &tokens, std::any data)
{
	token result;
	result.type = tokens.token_type<text>();
	result.start = tokens.offset+1;

	char base = tokens.next_char();

	bool escaped = false;
	bool done = false;
	char character;

	while (!done)
	{
		character = tokens.next_char();
		if (character == '\0')
		{
			tokens.token_error((string)"expected \'" + base + "\'", __FILE__, __LINE__);
			tokens.prev_char();
			break;
		}

		if (escaped)
			escaped = false;
		else if (character == '\\')
			escaped = true;
		else if (character == base)
			done = true;
	}

	result.end = tokens.offset+1;
	return result;
}

bool text::is_next(tokenizer &tokens, int i, std::any data)
{
	return tokens.peek_char(i) == '\"';
}

}
