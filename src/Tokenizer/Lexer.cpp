#include <iostream>
#include <cstring>
#include "../../include/Tokenizer/Lexer.hpp"

Lexer::Lexer::Lexer(std::string& content)
    : content(content),
      cursor(0),
      line(0),
      start_of_line(0),
      previousType(TK_EOS),
      pendingControlParen(false),
      closedControlParen(false) {
}

Lexer::Lexer::Lexer(const char* content)
    : content(content),
      cursor(0),
      line(0),
      start_of_line(0),
      previousType(TK_EOS),
      pendingControlParen(false),
      closedControlParen(false) {
}

std::vector<Lexer::Token> Lexer::Lexer::tokenize() {
    std::vector<Token> tokens;
    this->previousType = TK_EOS;
    this->parenStack.clear();
    this->pendingControlParen = false;
    this->closedControlParen = false;
    while (!this->content.empty()) {
        Token token = this->nextToken();
        if (token.type == TK_EOS) {
            break;
        }
        tokens.push_back(token);
    }
    return tokens;
}

void Lexer::Lexer::leftTrim() {
    while (this->cursor < this->content.size() &&
           Token::isSkippable(this->content[this->cursor])) {
        this->cursor++;
    }
}

Lexer::Token Lexer::Lexer::nextToken() {
    Token token = this->scanToken();

    switch (token.type) {
        case TK_IF:
        case TK_WHILE:
        case TK_FOR:
        case TK_WITH:
        case TK_SWITCH:
        case TK_CATCH:
            this->pendingControlParen = true;
            this->closedControlParen = false;
            break;
        case TK_LPAREN:
            this->parenStack.push_back(this->pendingControlParen);
            this->pendingControlParen = false;
            this->closedControlParen = false;
            break;
        case TK_RPAREN:
            this->closedControlParen = !this->parenStack.empty() && this->parenStack.back();
            if (!this->parenStack.empty()) {
                this->parenStack.pop_back();
            }
            this->pendingControlParen = false;
            break;
        // A line break is not a token boundary for the control-head state
        // (ECMAScript 5.1 section 7.9): `if` newline `(x) /re/` must keep the
        // control flag, and `)` newline `/re/` must keep closedControlParen.
        case TK_EOL:
            break;
        default:
            this->pendingControlParen = false;
            this->closedControlParen = false;
            break;
    }

    // End-of-line is not a token for the purpose of the division/regex choice:
    // a line break does not end an expression (ECMAScript 5.1 section 7.9).
    if (token.type != TK_EOS && token.type != TK_EOL) {
        this->previousType = token.type;
    }
    return token;
}

bool Lexer::Lexer::isRegexAllowed() const {
    switch (this->previousType) {
        // Tokens that can end an expression: the next '/' is division.
        case TK_IDENTIFIER:
        case TK_NUMBER:
        case TK_STRING:
        case TK_REGEXP:
        case TK_THIS:
        case TK_UNDEFINED_LITERAL:
        case TK_NULL_LITERAL:
        case TK_FALSE_LITERAL:
        case TK_TRUE_LITERAL:
        case TK_RBRACK:
        case TK_INC:
        case TK_DEC:
            return false;
        // ')' ends an expression unless it closes a control statement head,
        // where a new statement (possibly a regex literal) starts.
        case TK_RPAREN:
            return this->closedControlParen;
        // Start of input, operators, '(', ',', ':', '[', '{', ';', '?', '=',
        // '!' and keywords such as return/typeof/case all expect an operand.
        // TK_RBRACE lands here on purpose: after a block a regex may start a
        // statement, so block-then-regex is the chosen behaviour. A division
        // after an object literal (`{} / 2`) is therefore misread as a regex;
        // fixing it needs a block/object brace stack, which is out of scope.
        default:
            return true;
    }
}

Lexer::Token Lexer::Lexer::scanToken() {
    this->leftTrim();
    if (this->cursor >= this->content.size()) {
        return Token(TK_EOS);
    }
    char ch = this->content[this->cursor];

    // Single line comment
    if (this->cursor + 1 < this->content.size() && ch == '/' && this->content[this->cursor + 1] == '/') {
        this->cursor += 1;
        while (this->cursor < this->content.size() && this->content[this->cursor] != '\n') {
            this->cursor++;
        }
        return this->scanToken();
    }

    // Multi-line comment
    if (this->cursor + 1 < this->content.size() && ch == '/' && this->content[this->cursor + 1] == '*') {
        this->cursor += 2;
        while (this->cursor < this->content.size() && (this->content[this->cursor] != '*' || this->content[this->cursor + 1] != '/')) {
            this->cursor++;
        }
        this->cursor += 2;
        return this->scanToken();
    }

    // Semicolon
    if (ch == ';') {
        this->cursor++;
        return {std::string(1, ch), TK_SEMICOLON, this->line, (this->cursor - this->start_of_line)};
    }

    // End of line
    if (ch == '\n' ||
        (ch == '\r' && this->cursor + 1 < this->content.size() && this->content[this->cursor + 1] == '\n')) {
        this->cursor += (ch == '\r' ? 2 : 1);
        this->line++;
        this->start_of_line = this->cursor;
        while (this->cursor < this->content.size() && (
                   this->content[this->cursor] == '\n' ||
                   (this->content[this->cursor] == '\r' && this->cursor + 1 < this->content.size() && this->content[this->cursor + 1] == '\n'))) {
            this->cursor += (this->content[this->cursor] == '\r' ? 2 : 1);
            this->line++;
            this->start_of_line = this->cursor;
        }
        return {std::string(1, '\n'), TK_EOL, this->line - 1, 0};
    }

    // String literal
    if (ch == '\'' || ch == '"') {
        std::string value;
        size_t backslash = 0;
        this->cursor++;
        while (this->cursor < this->content.size() &&
               (this->content[this->cursor] != ch || backslash % 2 != 0)) {
            if (this->content[this->cursor] == (ch == '\'' ? '"' : '\'')) {
                value += '\\';
            }
            backslash = (this->content[this->cursor] == '\\' ? backslash + 1 : 0);
            value += this->content[this->cursor];
            this->cursor++;
        }
        this->cursor++;
        return {value, TK_STRING, this->line, (this->cursor - this->start_of_line) - value.size()};
    }

    // Identifier or keyword
    if (Token::isSymbolStart(ch)) {
        std::string value;
        while (this->cursor < this->content.size() &&
               Token::isSymbol(this->content[this->cursor])) {
            value += this->content[this->cursor];
            this->cursor++;
        }
        if (Token::isAlpha(value)) {
            TokenType type = Token::isKeyword(value);
            if (type != TK_NOT_FOUND) {
                return {
                    value, type, this->line,
                    (this->cursor - this->start_of_line) - value.size()
                };
            }
            return {value, TK_IDENTIFIER, this->line, (this->cursor - this->start_of_line) - value.size()};
        }
    }

    // Number (integer or float)
    if (isdigit(ch) || (ch == '.' && isdigit(this->content[this->cursor + 1]))) {
        std::string value;
        while ((this->cursor < this->content.size() &&
                isalnum(this->content[this->cursor])) || this->content[this->cursor] == '-' || this->content[this->cursor] == '.' ||
               this->content[this->cursor] == 'e' || this->content[this->cursor] == 'E' || (this->content[this->cursor] == '+' &&
                                                                                            (this->cursor - 1 != 0 && this->content[this->cursor - 1] == 'e' || this->content[this->cursor - 1] == 'E'))) {
            value += this->content[this->cursor];
            this->cursor++;
        }
        return {value, TK_NUMBER, this->line, (this->cursor - this->start_of_line) - value.size()};
    }

    // Regex or division: a '/' only opens a regular expression literal where an
    // operand is expected, otherwise the operator table below emits division.
    if (ch == '/' && this->isRegexAllowed() && this->cursor + 1 < this->content.size() && this->content[this->cursor + 1] != '/' && this->content[this->cursor + 1] != '*') {
        std::string value;
        size_t backslash = 0;
        this->cursor++;
        value += '/';
        while (this->cursor < this->content.size() &&
               (this->content[this->cursor] != '/' || backslash % 2 != 0)) {
            backslash = (this->content[this->cursor] == '\\' ? backslash + 1 : 0);
            value += this->content[this->cursor];
            this->cursor++;
        }
        this->cursor++;
        value += '/';
        // Regex flags
        while (this->cursor < this->content.size() && isalpha(this->content[this->cursor])) {
            value += this->content[this->cursor];
            this->cursor++;
        }
        return {value, TK_REGEXP, this->line, (this->cursor - this->start_of_line) - value.size()};
    }

    for (size_t i = TK_QUAD_OP_LAST; i > TK_SIMPLE_OP_FIRST; i--) {
        if (TokenValue[i] == nullptr) {
            continue;
        }
        if (this->content.compare(this->cursor, strlen(TokenValue[i]), TokenValue[i]) == 0) {
            this->cursor += strlen(TokenValue[i]);
            return {TokenValue[i], static_cast<TokenType>(i), this->line, (this->cursor - this->start_of_line) - strlen(TokenValue[i])};
        }
    }
    return {};
}