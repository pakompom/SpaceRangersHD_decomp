#include "srhd/script/lexer.hpp"

#include "srhd/script/error.hpp"

#include <cctype>
#include <cstdint>

namespace srhd::script {
namespace {

bool is_ascii_letter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }

bool is_identifier_start(char c) { return is_ascii_letter(c) || c == '_'; }

bool is_identifier_char(char c) {
  return is_ascii_letter(c) || is_ascii_digit(c) || c == '_';
}

bool is_hex_digit(char c) {
  return is_ascii_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_binary_digit(char c) { return c == '0' || c == '1'; }

bool looks_like_suffix_number(const std::string& text) {
  if (text.size() < 2) {
    return false;
  }
  const char last = text.back();
  if (last == 'h' || last == 'H') {
    for (std::size_t i = 0; i + 1 < text.size(); ++i) {
      if (!is_hex_digit(text[i])) {
        return false;
      }
    }
    return true;
  }
  if (last == 'b' || last == 'B') {
    for (std::size_t i = 0; i + 1 < text.size(); ++i) {
      if (!is_binary_digit(text[i])) {
        return false;
      }
    }
    return true;
  }
  return false;
}

void append_utf8(std::string& out, std::uint32_t codepoint) {
  if (codepoint <= 0x7F) {
    out.push_back(static_cast<char>(codepoint));
  } else if (codepoint <= 0x7FF) {
    out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
    out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
    out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
  }
}

} // namespace

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

std::vector<Token> Lexer::tokenize() const {
  std::vector<Token> tokens;
  const std::string& source = source_;
  const std::size_t length = source.size();
  std::size_t index = 0;

  auto emit = [&](TokenKind kind, std::size_t position, std::string text = {}) {
    Token token;
    token.kind = kind;
    token.position = position;
    token.text = std::move(text);
    tokens.push_back(std::move(token));
  };

  while (index < length) {
    const char c = source[index];

    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' ||
        c == '\v') {
      ++index;
      continue;
    }

    if (c == '/' && index + 1 < length && source[index + 1] == '*') {
      const std::size_t start = index;
      int depth = 1;
      index += 2;
      while (index < length && depth > 0) {
        if (source[index] == '/' && index + 1 < length &&
            source[index + 1] == '*') {
          ++depth;
          index += 2;
        } else if (source[index] == '*' && index + 1 < length &&
                   source[index + 1] == '/') {
          --depth;
          index += 2;
        } else {
          ++index;
        }
      }
      if (depth != 0) {
        throw ScriptError("Unterminated block comment", start);
      }
      continue;
    }

    if (c == '/' && index + 1 < length && source[index + 1] == '/') {
      index += 2;
      while (index < length && source[index] != '\r' && source[index] != '\n') {
        ++index;
      }
      continue;
    }

    if (c == '"' || c == '\'') {
      const std::size_t start = index;
      ++index;
      std::string text;
      bool closed = false;
      while (index < length) {
        const char current = source[index];
        if (current == '"' || current == '\'') {
          ++index;
          closed = true;
          break;
        }
        if (current == '\\') {
          if (index + 1 >= length) {
            text.push_back('\\');
            ++index;
            continue;
          }
          const char escape = source[index + 1];
          if (escape == '\\') {
            text.push_back('\\');
            index += 2;
          } else if (escape == '"') {
            text.push_back('"');
            index += 2;
          } else if (escape == '\'') {
            text.push_back('\'');
            index += 2;
          } else if (escape == 'n') {
            text.append("\r\n");
            index += 2;
          } else if (escape == 'x') {
            index += 2;
            std::uint32_t value = 0;
            int digits = 0;
            while (index < length && digits < 4) {
              const char h = source[index];
              std::uint32_t digit = 0;
              if (h >= '0' && h <= '9') {
                digit = static_cast<std::uint32_t>(h - '0');
              } else if (h >= 'a' && h <= 'f') {
                digit = static_cast<std::uint32_t>(h - 'a' + 10);
              } else if (h >= 'A' && h <= 'F') {
                digit = static_cast<std::uint32_t>(h - 'A' + 10);
              } else {
                break;
              }
              value = value * 16u + digit;
              ++digits;
              ++index;
            }
            append_utf8(text, value);
          } else {
            text.push_back('\\');
            ++index;
          }
          continue;
        }
        text.push_back(current);
        ++index;
      }
      if (!closed) {
        throw ScriptError("Unterminated string literal", start);
      }
      emit(TokenKind::String, start, std::move(text));
      continue;
    }

    if (is_ascii_digit(c)) {
      const std::size_t start = index;
      while (index < length && is_ascii_digit(source[index])) {
        ++index;
      }
      bool is_float = false;
      if (index + 1 < length && source[index] == '.' &&
          is_ascii_digit(source[index + 1])) {
        is_float = true;
        ++index;
        while (index < length && is_ascii_digit(source[index])) {
          ++index;
        }
      }
      if (index < length && (source[index] == 'e' || source[index] == 'E')) {
        std::size_t probe = index + 1;
        if (probe < length &&
            (source[probe] == '+' || source[probe] == '-')) {
          ++probe;
        }
        if (probe < length && is_ascii_digit(source[probe])) {
          is_float = true;
          index = probe;
          while (index < length && is_ascii_digit(source[index])) {
            ++index;
          }
        }
      }
      if (!is_float && index < length &&
          (source[index] == 'h' || source[index] == 'H')) {
        ++index;
      } else if (!is_float && index < length &&
                 (source[index] == 'b' || source[index] == 'B')) {
        bool all_binary = true;
        for (std::size_t i = start; i < index; ++i) {
          if (!is_binary_digit(source[i])) {
            all_binary = false;
            break;
          }
        }
        if (all_binary) {
          ++index;
        }
      }
      emit(TokenKind::Number, start, source.substr(start, index - start));
      continue;
    }

    if (is_identifier_start(c)) {
      const std::size_t start = index;
      while (index < length && is_identifier_char(source[index])) {
        ++index;
      }
      std::string text = source.substr(start, index - start);
      const TokenKind kind = looks_like_suffix_number(text) ? TokenKind::Number
                                                            : TokenKind::Identifier;
      emit(kind, start, std::move(text));
      continue;
    }

    const auto two = [&](char second) {
      return index + 1 < length && source[index + 1] == second;
    };

    switch (c) {
    case '(':
      emit(TokenKind::LParen, index);
      ++index;
      break;
    case ')':
      emit(TokenKind::RParen, index);
      ++index;
      break;
    case '{':
      emit(TokenKind::LBrace, index);
      ++index;
      break;
    case '}':
      emit(TokenKind::RBrace, index);
      ++index;
      break;
    case '[':
      emit(TokenKind::LBracket, index);
      ++index;
      break;
    case ']':
      emit(TokenKind::RBracket, index);
      ++index;
      break;
    case ';':
      emit(TokenKind::Semicolon, index);
      ++index;
      break;
    case ':':
      emit(TokenKind::Colon, index);
      ++index;
      break;
    case ',':
      emit(TokenKind::Comma, index);
      ++index;
      break;
    case '.':
      emit(TokenKind::Dot, index);
      ++index;
      break;
    case '+':
      emit(TokenKind::Plus, index);
      ++index;
      break;
    case '-':
      if (two('>')) {
        emit(TokenKind::Arrow, index);
        index += 2;
      } else {
        emit(TokenKind::Minus, index);
        ++index;
      }
      break;
    case '*':
      emit(TokenKind::Star, index);
      ++index;
      break;
    case '/':
      emit(TokenKind::Slash, index);
      ++index;
      break;
    case '%':
      emit(TokenKind::Percent, index);
      ++index;
      break;
    case '^':
      emit(TokenKind::Caret, index);
      ++index;
      break;
    case '~':
      emit(TokenKind::Tilde, index);
      ++index;
      break;
    case '&':
      if (two('&')) {
        emit(TokenKind::AndAnd, index);
        index += 2;
      } else {
        emit(TokenKind::Amp, index);
        ++index;
      }
      break;
    case '|':
      if (two('|')) {
        emit(TokenKind::OrOr, index);
        index += 2;
      } else {
        emit(TokenKind::Pipe, index);
        ++index;
      }
      break;
    case '!':
      if (two('=')) {
        emit(TokenKind::NotEqual, index);
        index += 2;
      } else {
        emit(TokenKind::Bang, index);
        ++index;
      }
      break;
    case '<':
      if (two('<')) {
        emit(TokenKind::ShiftLeft, index);
        index += 2;
      } else if (two('=')) {
        emit(TokenKind::LessEqual, index);
        index += 2;
      } else {
        emit(TokenKind::Less, index);
        ++index;
      }
      break;
    case '>':
      if (two('>')) {
        emit(TokenKind::ShiftRight, index);
        index += 2;
      } else if (two('=')) {
        emit(TokenKind::GreaterEqual, index);
        index += 2;
      } else {
        emit(TokenKind::Greater, index);
        ++index;
      }
      break;
    case '=':
      if (two('=')) {
        emit(TokenKind::Equal, index);
        index += 2;
      } else {
        emit(TokenKind::Assign, index);
        ++index;
      }
      break;
    default:
      throw ScriptError(std::string("Unexpected character: ") + c, index);
    }
  }

  emit(TokenKind::End, length);
  return tokens;
}

const char* token_kind_name(TokenKind kind) noexcept {
  switch (kind) {
  case TokenKind::End:
    return "end of input";
  case TokenKind::Identifier:
    return "identifier";
  case TokenKind::Number:
    return "number";
  case TokenKind::String:
    return "string";
  case TokenKind::LParen:
    return "'('";
  case TokenKind::RParen:
    return "')'";
  case TokenKind::LBrace:
    return "'{'";
  case TokenKind::RBrace:
    return "'}'";
  case TokenKind::LBracket:
    return "'['";
  case TokenKind::RBracket:
    return "']'";
  case TokenKind::Semicolon:
    return "';'";
  case TokenKind::Colon:
    return "':'";
  case TokenKind::Comma:
    return "','";
  case TokenKind::Dot:
    return "'.'";
  case TokenKind::Arrow:
    return "'->'";
  case TokenKind::Plus:
    return "'+'";
  case TokenKind::Minus:
    return "'-'";
  case TokenKind::Star:
    return "'*'";
  case TokenKind::Slash:
    return "'/'";
  case TokenKind::Percent:
    return "'%'";
  case TokenKind::Caret:
    return "'^'";
  case TokenKind::Tilde:
    return "'~'";
  case TokenKind::Amp:
    return "'&'";
  case TokenKind::Pipe:
    return "'|'";
  case TokenKind::ShiftLeft:
    return "'<<'";
  case TokenKind::ShiftRight:
    return "'>>'";
  case TokenKind::Bang:
    return "'!'";
  case TokenKind::AndAnd:
    return "'&&'";
  case TokenKind::OrOr:
    return "'||'";
  case TokenKind::Assign:
    return "'='";
  case TokenKind::Equal:
    return "'=='";
  case TokenKind::NotEqual:
    return "'!='";
  case TokenKind::Less:
    return "'<'";
  case TokenKind::Greater:
    return "'>'";
  case TokenKind::LessEqual:
    return "'<='";
  case TokenKind::GreaterEqual:
    return "'>='";
  }
  return "token";
}

} // namespace srhd::script
