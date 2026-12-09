#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace srhd::script {

enum class TokenKind {
  End,
  Identifier,
  Number,
  String,
  LParen,
  RParen,
  LBrace,
  RBrace,
  LBracket,
  RBracket,
  Semicolon,
  Colon,
  Comma,
  Dot,
  Arrow,
  Plus,
  Minus,
  Star,
  Slash,
  Percent,
  Caret,
  Tilde,
  Amp,
  Pipe,
  ShiftLeft,
  ShiftRight,
  Bang,
  AndAnd,
  OrOr,
  Assign,
  Equal,
  NotEqual,
  Less,
  Greater,
  LessEqual,
  GreaterEqual,
};

struct Token {
  TokenKind kind = TokenKind::End;
  std::string text;
  std::size_t position = 0;
};

class Lexer {
public:
  explicit Lexer(std::string source);

  std::vector<Token> tokenize() const;

  const std::string& source() const noexcept { return source_; }

private:
  std::string source_;
};

const char* token_kind_name(TokenKind kind) noexcept;

} // namespace srhd::script
