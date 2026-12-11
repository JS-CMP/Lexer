#ifndef LEXER_HPP
#define LEXER_HPP

#include <vector>
#include "Token.hpp"

namespace Lexer {
    class Lexer {
    public:
        explicit Lexer(std::string &content);
        explicit Lexer(const char *content);

        std::vector<Token> tokenize();
        Token nextToken();

        void leftTrim();

        std::string content;
        size_t cursor;
        size_t line;
        size_t start_of_line;

    private:
        // Scans one token without updating the contextual state.
        Token scanToken();

        // A '/' starts a regular expression literal only where an operand is
        // expected (ECMAScript 5.1 section 7.8.5); elsewhere it is division.
        bool isRegexAllowed() const;

        TokenType previousType;
        // True when the parenthesis being opened follows if/while/for/with/
        // switch/catch, so the matching ')' is followed by a statement.
        std::vector<bool> parenStack;
        bool pendingControlParen;
        bool closedControlParen;
    };
}

#endif //LEXER_HPP
