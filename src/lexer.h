#ifndef LEXER_H_
#define LEXER_H_

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "arena.h"

typedef struct {
    uint64_t line;
    uint64_t col;
} SourceLocation;

typedef enum {
    // Single-char ASCII tokens (values == ASCII codes)
    TOK_LPAREN = '(',
    TOK_RPAREN = ')',
    TOK_LBRACE = '{',
    TOK_RBRACE = '}',
    TOK_LBRACK = '[',
    TOK_RBRACK = ']',
    TOK_SEMI = ';',
    TOK_COMMA = ',',
    TOK_COLON = ':',
    TOK_DOT = '.',
    TOK_AT = '@',
    TOK_UNDER = '_',
    TOK_PLUS = '+',
    TOK_MINUS = '-',
    TOK_STAR = '*',
    TOK_SLASH = '/',
    TOK_PERCENT = '%',
    TOK_ASSIGN = '=',
    TOK_BANG = '!',
    TOK_TILDE = '~',
    TOK_AMP = '&',
    TOK_PIPE = '|',
    TOK_CARET = '^',
    TOK_LT = '<',
    TOK_GT = '>',

    // Multi-char tokens & keywords start at 256
    TOK_EOF = 256,
    TOK_ERROR,

    TOK_IDENT,
    TOK_INT_LIT,
    TOK_FLOAT_LIT,
    TOK_CHAR_LIT,
    TOK_STRING_LIT,

    // Multi-char operators
    TOK_ARROW, // ->
    /* TOK_DOT_DOT,  // .. */
    /* TOK_ELLIPSIS, // ... */
    /* TOK_COLON_EQ, // := */
    TOK_EQ,  // ==
    TOK_NE,  // !=
    TOK_LE,  // <=
    TOK_GE,  // >=
    TOK_AND, // &&
    TOK_OR,  // ||
    TOK_SHL, // <<
    TOK_SHR, // >>
    /* TOK_ADD_EQ,   // += */
    /* TOK_SUB_EQ,   // -= */
    /* TOK_MUL_EQ,   // *= */
    /* TOK_DIV_EQ,   // /= */
    /* TOK_MOD_EQ,   // %= */
    /* TOK_AND_EQ,   // &= */
    /* TOK_OR_EQ,    // |= */
    /* TOK_XOR_EQ,   // ^= */
    /* TOK_SHL_EQ,   // <<= */
    /* TOK_SHR_EQ,   // >>= */

    // Keywords
    TOK_KW_IMPORT,
    TOK_KW_PUB,
    TOK_KW_FN,
    TOK_KW_STRUCT,
    TOK_KW_UNION,
    TOK_KW_ENUM,
    TOK_KW_TYPE,
    TOK_KW_DISTINCT,
    TOK_KW_VAR,
    TOK_KW_CONST,
    /* TOK_KW_INTERFACE, */
    /* TOK_KW_IMPL, */
    TOK_KW_IF,
    TOK_KW_ELSE,
    TOK_KW_WHILE,
    TOK_KW_DO,
    TOK_KW_FOR,
    TOK_KW_BREAK,
    TOK_KW_CONTINUE,
    TOK_KW_RETURN,
    TOK_KW_DEFER,
    // Types
    TOK_KW_VOID,
    TOK_KW_BOOL,
    TOK_KW_CHAR,
    TOK_KW_STR,
    TOK_KW_ANY,
    TOK_KW_I8,
    TOK_KW_I16,
    TOK_KW_I32,
    TOK_KW_I64,
    TOK_KW_ISIZE,
    TOK_KW_U8,
    TOK_KW_U16,
    TOK_KW_U32,
    TOK_KW_U64,
    TOK_KW_USIZE,
    TOK_KW_F32,
    TOK_KW_F64,
    TOK_KW_TRUE,
    TOK_KW_FALSE,
    TOK_KW_NULL,
    TOK_KW_AS,
} TokenType;

typedef struct {
    // Pointers inside the file
    const char *source;
    const char *curr;
    const char *end;
    uint64_t source_len;
    Arena *arena;

    // Token related
    TokenType tok_type;
    const char *tok_start;
    const char *tok_end;
    union {
        uint64_t uval;
        double dval;
        uint32_t ch;
        struct {
            const char *ptr;
            size_t len;
        } str;
        const char *error_str;
    } val;

    // Rewind related
    bool has_unget;
} Lexer;

bool lexer_init(Lexer *lexer, Arena *arena, const char *source, uint64_t len);
bool lexer_lex(Lexer *lexer);
bool lexer_unget(Lexer *lexer);
SourceLocation lexer_loc(const Lexer *lexer, const char *pos);

#endif // LEXER_H_
