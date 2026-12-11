#include "Tokenizer/Lexer.hpp"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace {

struct ExpectedToken {
    Lexer::TokenType type;
    std::string value;
};

std::vector<Lexer::Token> tokenizeSkippingEol(const std::string& code) {
    std::string source = code;
    Lexer::Lexer lexer(source);
    std::vector<Lexer::Token> tokens;
    for (const auto& token : lexer.tokenize()) {
        if (token.type != Lexer::TK_EOL) {
            tokens.push_back(token);
        }
    }
    return tokens;
}

void expectTokens(const std::string& code, const std::vector<ExpectedToken>& expected) {
    std::vector<Lexer::Token> actual = tokenizeSkippingEol(code);
    ASSERT_EQ(actual.size(), expected.size()) << "token count for: " << code;
    for (size_t i = 0; i < expected.size(); i++) {
        SCOPED_TRACE("token " + std::to_string(i) + " of: " + code);
        EXPECT_EQ(actual[i].type, expected[i].type);
        EXPECT_EQ(actual[i].value, expected[i].value);
    }
}

} // namespace

// A '/' after an operand is division, not the start of a regex literal.
TEST(LexerDivisionAmbiguity, DivisionAfterIdentifier) {
    expectTokens("a / b", {{Lexer::TK_IDENTIFIER, "a"}, {Lexer::TK_DIV, "/"}, {Lexer::TK_IDENTIFIER, "b"}});
}

// '/=' is the division assignment operator, not a regex starting with '='.
TEST(LexerDivisionAmbiguity, DivisionAssignment) {
    expectTokens("a /= b", {{Lexer::TK_IDENTIFIER, "a"}, {Lexer::TK_ASSIGN_DIV, "/="}, {Lexer::TK_IDENTIFIER, "b"}});
}

// A '/' is a regex literal where an operand is expected.
TEST(LexerDivisionAmbiguity, RegexAfterReturn) {
    expectTokens("return /x/", {{Lexer::TK_RETURN, "return"}, {Lexer::TK_REGEXP, "/x/"}});
}

TEST(LexerDivisionAmbiguity, RegexAfterAssign) {
    expectTokens("x = /a/g", {{Lexer::TK_IDENTIFIER, "x"}, {Lexer::TK_ASSIGN, "="}, {Lexer::TK_REGEXP, "/a/g"}});
}

TEST(LexerDivisionAmbiguity, RegexAfterControlParen) {
    expectTokens("if (a) /b/.test(s)",
                 {{Lexer::TK_IF, "if"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "a"},
                  {Lexer::TK_RPAREN, ")"},
                  {Lexer::TK_REGEXP, "/b/"},
                  {Lexer::TK_PERIOD, "."},
                  {Lexer::TK_IDENTIFIER, "test"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "s"},
                  {Lexer::TK_RPAREN, ")"}});
}

TEST(LexerDivisionAmbiguity, DivisionAfterOrdinaryParen) {
    expectTokens("(a + b) / 2",
                 {{Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "a"},
                  {Lexer::TK_ADD, "+"},
                  {Lexer::TK_IDENTIFIER, "b"},
                  {Lexer::TK_RPAREN, ")"},
                  {Lexer::TK_DIV, "/"},
                  {Lexer::TK_NUMBER, "2"}});
}

TEST(LexerDivisionAmbiguity, DivisionAfterCall) {
    expectTokens("f() / 2",
                 {{Lexer::TK_IDENTIFIER, "f"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_RPAREN, ")"},
                  {Lexer::TK_DIV, "/"},
                  {Lexer::TK_NUMBER, "2"}});
}

TEST(LexerDivisionAmbiguity, ChainedDivision) {
    expectTokens("1 / 2 / 3",
                 {{Lexer::TK_NUMBER, "1"},
                  {Lexer::TK_DIV, "/"},
                  {Lexer::TK_NUMBER, "2"},
                  {Lexer::TK_DIV, "/"},
                  {Lexer::TK_NUMBER, "3"}});
}

// A line comment consumes the slashes; it is never a regex or a division.
TEST(LexerDivisionAmbiguity, LineCommentIsNotRegex) {
    expectTokens("a = 4; // a / b /c/",
                 {{Lexer::TK_IDENTIFIER, "a"},
                  {Lexer::TK_ASSIGN, "="},
                  {Lexer::TK_NUMBER, "4"},
                  {Lexer::TK_SEMICOLON, ";"}});
}

// A regex literal may follow a line comment when an operand is expected.
TEST(LexerDivisionAmbiguity, RegexAfterLineComment) {
    expectTokens("x = //comment\n/b/g",
                 {{Lexer::TK_IDENTIFIER, "x"}, {Lexer::TK_ASSIGN, "="}, {Lexer::TK_REGEXP, "/b/g"}});
}

// A block comment ends before the division operator.
TEST(LexerDivisionAmbiguity, DivisionAfterBlockComment) {
    expectTokens("a /* c */ / b",
                 {{Lexer::TK_IDENTIFIER, "a"}, {Lexer::TK_DIV, "/"}, {Lexer::TK_IDENTIFIER, "b"}});
}

// ']' ends an operand, so the following '/' is division.
TEST(LexerDivisionAmbiguity, DivisionAfterBracket) {
    expectTokens("a[0] / 2",
                 {{Lexer::TK_IDENTIFIER, "a"},
                  {Lexer::TK_LBRACK, "["},
                  {Lexer::TK_NUMBER, "0"},
                  {Lexer::TK_RBRACK, "]"},
                  {Lexer::TK_DIV, "/"},
                  {Lexer::TK_NUMBER, "2"}});
}

// A line break between a control keyword and its '(' does not break the head.
TEST(LexerDivisionAmbiguity, RegexAfterControlKeywordAcrossNewline) {
    expectTokens("if\n(x) /re/",
                 {{Lexer::TK_IF, "if"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "x"},
                  {Lexer::TK_RPAREN, ")"},
                  {Lexer::TK_REGEXP, "/re/"}});
}

// A line break after the control head still starts a regex statement body.
TEST(LexerDivisionAmbiguity, RegexAfterControlParenAcrossNewline) {
    expectTokens("if (x)\n/re/.test(s)",
                 {{Lexer::TK_IF, "if"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "x"},
                  {Lexer::TK_RPAREN, ")"},
                  {Lexer::TK_REGEXP, "/re/"},
                  {Lexer::TK_PERIOD, "."},
                  {Lexer::TK_IDENTIFIER, "test"},
                  {Lexer::TK_LPAREN, "("},
                  {Lexer::TK_IDENTIFIER, "s"},
                  {Lexer::TK_RPAREN, ")"}});
}
