#include "lexer.h"

#include "utils.h"

#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    LEXER_ER_COMPLETE,
    LEXER_ER_UNTERMINATED_BC,
    LEXER_ER_INVALID_INT,
    LEXER_ER_INT_OVERFLOW,
    LEXER_ER_INVALID_FLOAT,
    LEXER_ER_FLOAT_TOO_LONG,
    LEXER_ER_UNTERMINATED_STR,
    LEXER_ER_INVALID_ESCAPE,
    LEXER_ER_EMPTY_OR_UNTERMINATED_CHAR,
    LEXER_ER_INVALID_CHAR,
    LEXER_ER_EXPECTED_CHAR_QUOTE,
    LEXER_ER_NO_ARENA,
    LEXER_ER_UNEXPECTED_CHAR,
} LexerError;

static const char *const errors[] = {
    [LEXER_ER_COMPLETE] = "File has been completely lexed",
    [LEXER_ER_UNTERMINATED_BC] = "Unterminated block comment",
    [LEXER_ER_INVALID_INT] = "Invalid integer literal",
    [LEXER_ER_INT_OVERFLOW] = "Integer literal overflow",
    [LEXER_ER_INVALID_FLOAT] = "Invalid float literal",
    [LEXER_ER_FLOAT_TOO_LONG] = "Float literal too long",
    [LEXER_ER_UNTERMINATED_STR] = "Unterminated string literal",
    [LEXER_ER_INVALID_ESCAPE] = "Invalid escape sequence",
    [LEXER_ER_EMPTY_OR_UNTERMINATED_CHAR] =
        "Empty or unterminated char literal",
    [LEXER_ER_INVALID_CHAR] = "Invalid char literal",
    [LEXER_ER_EXPECTED_CHAR_QUOTE] = "Expected closing quote in char literal",
    [LEXER_ER_NO_ARENA] = "Arena is required to unescape string literal",
    [LEXER_ER_UNEXPECTED_CHAR] = "Unexpected character",
};

typedef struct {
    const char *kw;
    size_t len;
    TokenType kind;
} KwEntry;

#define KW(str, kind) {str, sizeof(str) - 1, kind}

/* , KW("interface",TOK_), KW("impl",TOK_) */

static const KwEntry keywords[] = {
    KW("import", TOK_KW_IMPORT),
    KW("pub", TOK_KW_PUB),
    KW("fn", TOK_KW_FN),
    KW("struct", TOK_KW_STRUCT),
    KW("union", TOK_KW_UNION),
    KW("enum", TOK_KW_ENUM),
    KW("type", TOK_KW_TYPE),
    KW("distinct", TOK_KW_DISTINCT),
    KW("var", TOK_KW_VAR),
    KW("const", TOK_KW_CONST),
    KW("if", TOK_KW_IF),
    KW("else", TOK_KW_ELSE),
    KW("while", TOK_KW_WHILE),
    KW("do", TOK_KW_DO),
    KW("for", TOK_KW_FOR),
    KW("break", TOK_KW_BREAK),
    KW("continue", TOK_KW_CONTINUE),
    KW("return", TOK_KW_RETURN),
    KW("defer", TOK_KW_DEFER),
    KW("void", TOK_KW_VOID),
    KW("bool", TOK_KW_BOOL),
    KW("char", TOK_KW_CHAR),
    KW("str", TOK_KW_STR),
    KW("any", TOK_KW_ANY),
    KW("i8", TOK_KW_I8),
    KW("i16", TOK_KW_I16),
    KW("i32", TOK_KW_I32),
    KW("i64", TOK_KW_I64),
    KW("isize", TOK_KW_ISIZE),
    KW("u8", TOK_KW_U8),
    KW("u16", TOK_KW_U16),
    KW("u32", TOK_KW_U32),
    KW("u64", TOK_KW_U64),
    KW("usize", TOK_KW_USIZE),
    KW("f32", TOK_KW_F32),
    KW("f64", TOK_KW_F64),
    KW("true", TOK_KW_TRUE),
    KW("false", TOK_KW_FALSE),
    KW("null", TOK_KW_NULL),
    KW("as", TOK_KW_AS),
};

static bool lexer_skip_trivia(Lexer *lexer);
static bool lexer_is_ident_beg(char c);
static bool lexer_is_ident(char c);
static TokenType lexer_lookup_keyword(const char *start, size_t len);
static bool is_dec_digit(char c);
static int digit_value(char c);
static bool lex_error(Lexer *l, LexerError err);
static bool lexer_lex_number(Lexer *l, char first);
static size_t utf8_decode(const uint8_t *p, const uint8_t *end,
                          uint32_t *out_cp);
static size_t utf8_encode(uint32_t cp, uint8_t out[4]);
static bool lexer_parse_escape(const char **p, const char *end,
                               uint32_t *out_cp, bool *out_is_raw_byte);
static bool lexer_lex_string(Lexer *l);
static bool lexer_lex_char(Lexer *l);

bool lexer_init(Lexer *lexer, Arena *arena, const char *source, uint64_t len) {
    if (lexer == NULL)
        ERR("Lexer can't be empty");
    if (source == NULL)
        ERR("Source can't be empty");

    *lexer = (Lexer){.source = source,
                     .source_len = len,
                     .curr = source,
                     .end = source + len,
                     .arena = arena,
                     .has_unget = false,
                     .tok_end = NULL,
                     .tok_start = NULL};

    return true;
}

bool lexer_lex(Lexer *lexer) {
    if (lexer->has_unget) {
        lexer->has_unget = false;
        return lexer->tok_type != TOK_EOF;
    }
    // Skipping whitespaces and comments
    if (!lexer_skip_trivia(lexer))
        return true;
    // File end reached
    if (lexer->curr >= lexer->end) {
        lexer->tok_type = TOK_EOF;
        lexer->tok_start = lexer->tok_end = lexer->curr;
        return false;
    }
    lexer->tok_start = lexer->curr;
    char c = *lexer->curr++;
    // Checking the Indentifier
    if (lexer_is_ident_beg(c)) {
        while (lexer->curr < lexer->end && lexer_is_ident(*lexer->curr)) {
            lexer->curr++;
        }
        lexer->tok_end = lexer->curr;
        size_t len = (size_t)(lexer->tok_end - lexer->tok_start);
        if (len == 1 && c == '_') {
            lexer->tok_type = TOK_UNDER;
        } else {
            lexer->tok_type = lexer_lookup_keyword(lexer->tok_start, len);
        }
        return true;
    }
    // Checking the Number
    if (is_dec_digit(c)) {
        return lexer_lex_number(lexer, c);
    }
    // Checking String Literal
    if (c == '"') {
        return lexer_lex_string(lexer);
    }
    // Checking Char Literal
    if (c == '\'') {
        return lexer_lex_char(lexer);
    }

    // Operators & Punctuation (maximal munch: 2-char -> 1-char)
    bool has_next = lexer->curr < lexer->end;
    char next = has_next ? *lexer->curr : '\0';

    switch (c) {
    case '-':
        if (has_next && next == '>') {
            lexer->curr++;
            lexer->tok_type = TOK_ARROW;
        } else {
            lexer->tok_type = TOK_MINUS;
        }
        break;
    case '=':
        if (has_next && next == '=') {
            lexer->curr++;
            lexer->tok_type = TOK_EQ;
        } else {
            lexer->tok_type = TOK_ASSIGN;
        }
        break;
    case '!':
        if (has_next && next == '=') {
            lexer->curr++;
            lexer->tok_type = TOK_NE;
        } else {
            lexer->tok_type = TOK_BANG;
        }
        break;
    case '<':
        if (has_next && next == '=') {
            lexer->curr++;
            lexer->tok_type = TOK_LE;
        } else if (has_next && next == '<') {
            lexer->curr++;
            lexer->tok_type = TOK_SHL;
        } else {
            lexer->tok_type = TOK_LT;
        }
        break;
    case '>':
        if (has_next && next == '=') {
            lexer->curr++;
            lexer->tok_type = TOK_GE;
        } else if (has_next && next == '>') {
            lexer->curr++;
            lexer->tok_type = TOK_SHR;
        } else {
            lexer->tok_type = TOK_GT;
        }
        break;
    case '&':
        if (has_next && next == '&') {
            lexer->curr++;
            lexer->tok_type = TOK_AND;
        } else {
            lexer->tok_type = TOK_AMP;
        }
        break;
    case '|':
        if (has_next && next == '|') {
            lexer->curr++;
            lexer->tok_type = TOK_OR;
        } else {
            lexer->tok_type = TOK_PIPE;
        }
        break;
    case '(':
    case ')':
    case '{':
    case '}':
    case '[':
    case ']':
    case ';':
    case ',':
    case ':':
    case '.':
    case '@':
    case '+':
    case '*':
    case '/':
    case '%':
    case '~':
    case '^':
        lexer->tok_type = (TokenType)(unsigned char)c;
        break;
    default:
        return lex_error(lexer, LEXER_ER_UNEXPECTED_CHAR);
    }

    lexer->tok_end = lexer->curr;
    return true;
}

bool lexer_unget(Lexer *lexer) {
    if (!lexer || lexer->has_unget)
        return false;
    lexer->has_unget = true;
    return true;
}

static bool lexer_skip_trivia(Lexer *l) {
    while (l->curr < l->end) {
        char c = *l->curr;

        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            l->curr++;
            continue;
        }

        if (c == '/' && l->curr + 1 < l->end) {
            if (l->curr[1] == '/') {
                l->curr += 2;
                while (l->curr < l->end && *l->curr != '\n')
                    l->curr++;
                continue;
            }
            if (l->curr[1] == '*') {
                const char *bc_start = l->curr;
                l->curr += 2;
                int depth = 1;
                while (l->curr < l->end && depth > 0) {
                    if (l->curr[0] == '/' && l->curr + 1 < l->end &&
                        l->curr[1] == '*') {
                        depth++;
                        l->curr += 2;
                    } else if (l->curr[0] == '*' && l->curr + 1 < l->end &&
                               l->curr[1] == '/') {
                        depth--;
                        l->curr += 2;
                    } else {
                        l->curr++;
                    }
                }
                if (depth > 0) {
                    l->tok_start = bc_start;
                    lex_error(l, LEXER_ER_UNTERMINATED_BC);
                    return false;
                }
                continue;
            }
        }

        break;
    }
    return true;
}

static bool lexer_is_ident_beg(char c) {
    if ('a' <= c && c <= 'z')
        return true;
    if ('A' <= c && c <= 'Z')
        return true;
    if (c == '_')
        return true;
    return false;
}

static bool lexer_is_ident(char c) {
    if ('a' <= c && c <= 'z')
        return true;
    if ('A' <= c && c <= 'Z')
        return true;
    if ('0' <= c && c <= '9')
        return true;
    if (c == '_')
        return true;
    return false;
}

static TokenType lexer_lookup_keyword(const char *start, size_t len) {
    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
        if (keywords[i].len == len && memcmp(start, keywords[i].kw, len) == 0)
            return keywords[i].kind;
    }
    return TOK_IDENT;
}
static bool is_dec_digit(char c) {
    return c >= '0' && c <= '9';
}

static int digit_value(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F')
        return 10 + (c - 'A');
    return -1;
}

static bool lex_error(Lexer *l, LexerError err) {
    l->tok_type = TOK_ERROR;
    l->tok_end = l->curr;
    l->val.error_str = errors[err];
    return true;
}

static bool lexer_lex_number(Lexer *l, char first) {
    if (first == '0' && l->curr < l->end) {
        uint64_t base = 0;
        char p = *l->curr;
        if (p == 'x' || p == 'X')
            base = 16;
        else if (p == 'b' || p == 'B')
            base = 2;
        else if (p == 'o' || p == 'O')
            base = 8;

        if (base != 0) {
            l->curr++; // consume x / b / o
            uint64_t val = 0;
            size_t digits = 0;
            bool overflow = false;

            while (l->curr < l->end) {
                char ch = *l->curr;
                if (ch == '_') {
                    l->curr++;
                    continue;
                }
                int d = digit_value(ch);
                if (d < 0 || (uint64_t)d >= base)
                    break;
                if (!overflow) {
                    if (val > (UINT64_MAX - (uint64_t)d) / base) {
                        overflow = true;
                    } else {
                        val = val * base + (uint64_t)d;
                    }
                }
                digits++;
                l->curr++;
            }

            if (l->curr < l->end && lexer_is_ident(*l->curr)) {
                while (l->curr < l->end && lexer_is_ident(*l->curr))
                    l->curr++;
                return lex_error(l, LEXER_ER_INVALID_INT);
            }
            if (digits == 0)
                return lex_error(l, LEXER_ER_INVALID_INT);
            if (overflow)
                return lex_error(l, LEXER_ER_INT_OVERFLOW);

            l->tok_type = TOK_INT_LIT;
            l->tok_end = l->curr;
            l->val.uval = val;
            return true;
        }
    }

    // Decimal integer or float
    uint64_t val = (uint64_t)(first - '0');
    bool overflow = false;

    while (l->curr < l->end) {
        char ch = *l->curr;
        if (ch == '_') {
            l->curr++;
            continue;
        }
        if (!is_dec_digit(ch))
            break;
        uint64_t d = (uint64_t)(ch - '0');
        if (!overflow) {
            if (val > (UINT64_MAX - d) / 10) {
                overflow = true;
            } else {
                val = val * 10 + d;
            }
        }
        l->curr++;
    }

    bool has_dot =
        (l->curr + 1 < l->end && l->curr[0] == '.' && is_dec_digit(l->curr[1]));
    bool has_exp =
        (l->curr < l->end && (l->curr[0] == 'e' || l->curr[0] == 'E'));

    if (has_dot || has_exp) {
        // Fractional part
        if (has_dot) {
            l->curr++;
            while (l->curr < l->end &&
                   (is_dec_digit(*l->curr) || *l->curr == '_'))
                l->curr++;
        }

        // Exponent part
        if (l->curr < l->end && (*l->curr == 'e' || *l->curr == 'E')) {
            l->curr++;
            if (l->curr < l->end && (*l->curr == '+' || *l->curr == '-'))
                l->curr++;
            size_t exp_digits = 0;
            while (l->curr < l->end) {
                if (*l->curr == '_') {
                    l->curr++;
                    continue;
                }
                if (!is_dec_digit(*l->curr))
                    break;
                exp_digits++;
                l->curr++;
            }
            if (exp_digits == 0)
                return lex_error(l, LEXER_ER_INVALID_FLOAT);
        }

        if (l->curr < l->end && lexer_is_ident(*l->curr)) {
            while (l->curr < l->end && lexer_is_ident(*l->curr))
                l->curr++;
            return lex_error(l, LEXER_ER_INVALID_FLOAT);
        }

        char buf[256];
        size_t n = 0;
        for (const char *p = l->tok_start; p < l->curr; p++) {
            if (*p == '_')
                continue;
            if (n + 1 >= sizeof(buf))
                return lex_error(l, LEXER_ER_FLOAT_TOO_LONG);
            buf[n++] = *p;
        }
        buf[n] = '\0';

        l->tok_type = TOK_FLOAT_LIT;
        l->tok_end = l->curr;
        l->val.dval = strtod(buf, NULL);
        return true;
    }

    if (l->curr < l->end && lexer_is_ident(*l->curr)) {
        while (l->curr < l->end && lexer_is_ident(*l->curr))
            l->curr++;
        return lex_error(l, LEXER_ER_INVALID_INT);
    }

    if (overflow)
        return lex_error(l, LEXER_ER_INT_OVERFLOW);

    l->tok_type = TOK_INT_LIT;
    l->tok_end = l->curr;
    l->val.uval = val;
    return true;
}

static size_t utf8_decode(const uint8_t *p, const uint8_t *end,
                          uint32_t *out_cp) {
    if (p >= end)
        return 0;
    uint8_t b0 = p[0];

    if (b0 < 0x80) {
        *out_cp = b0;
        return 1;
    }
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        if (p + 2 > end || (p[1] & 0xC0) != 0x80)
            return 0;
        *out_cp = ((uint32_t)(b0 & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
        return 2;
    }
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (p + 3 > end || (p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80)
            return 0;
        uint32_t cp = ((uint32_t)(b0 & 0x0F) << 12) |
                      ((uint32_t)(p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF))
            return 0;
        *out_cp = cp;
        return 3;
    }
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (p + 4 > end || (p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80 ||
            (p[3] & 0xC0) != 0x80)
            return 0;
        uint32_t cp = ((uint32_t)(b0 & 0x07) << 18) |
                      ((uint32_t)(p[1] & 0x3F) << 12) |
                      ((uint32_t)(p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
        if (cp < 0x10000 || cp > 0x10FFFF)
            return 0;
        *out_cp = cp;
        return 4;
    }
    return 0;
}

static size_t utf8_encode(uint32_t cp, uint8_t out[4]) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0;
    if (cp < 0x80) {
        out[0] = (uint8_t)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (uint8_t)(0xC0 | (cp >> 6));
        out[1] = (uint8_t)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (uint8_t)(0xE0 | (cp >> 12));
        out[1] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (uint8_t)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (uint8_t)(0xF0 | (cp >> 18));
    out[1] = (uint8_t)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (uint8_t)(0x80 | (cp & 0x3F));
    return 4;
}

static bool lexer_parse_escape(const char **p, const char *end,
                               uint32_t *out_cp, bool *out_is_raw_byte) {
    if (*p >= end)
        return false;
    *out_is_raw_byte = false;
    char esc = *(*p)++;
    switch (esc) {
    case 'n':
        *out_cp = '\n';
        return true;
    case 'r':
        *out_cp = '\r';
        return true;
    case 't':
        *out_cp = '\t';
        return true;
    case '0':
        *out_cp = '\0';
        return true;
    case '\\':
        *out_cp = '\\';
        return true;
    case '\'':
        *out_cp = '\'';
        return true;
    case '"':
        *out_cp = '"';
        return true;
    case 'x': {
        if (*p + 2 > end)
            return false;
        int hi = digit_value((*p)[0]);
        int lo = digit_value((*p)[1]);
        if (hi < 0 || lo < 0)
            return false;
        *p += 2;
        *out_cp = (uint32_t)((hi << 4) | lo);
        *out_is_raw_byte = true;
        return true;
    }
    case 'u': {
        if (*p >= end || **p != '{')
            return false;
        (*p)++; // consume '{'
        uint32_t cp = 0;
        size_t digits = 0;
        while (*p < end && **p != '}') {
            int d = digit_value(**p);
            if (d < 0)
                return false;
            if (digits >= 6)
                return false;
            cp = (cp << 4) | (uint32_t)d;
            digits++;
            (*p)++;
        }
        if (digits == 0 || *p >= end || **p != '}')
            return false;
        (*p)++; // consume '}'
        if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;
        *out_cp = cp;
        return true;
    }
    default:
        return false;
    }
}

static bool lexer_lex_string(Lexer *l) {
    const char *content_start = l->curr;
    bool has_escape = false;

    // Detect whether unescaping is needed
    while (l->curr < l->end) {
        char ch = *l->curr;
        if (ch == '"')
            break;
        if (ch == '\n')
            return lex_error(l, LEXER_ER_UNTERMINATED_STR);
        if (ch == '\\') {
            has_escape = true;
            l->curr++;
            if (l->curr >= l->end || *l->curr == '\n')
                return lex_error(l, LEXER_ER_UNTERMINATED_STR);
        }
        l->curr++;
    }

    if (l->curr >= l->end || *l->curr != '"')
        return lex_error(l, LEXER_ER_UNTERMINATED_STR);

    const char *content_end = l->curr;
    l->curr++; // consume closing '"'

    size_t raw_len = (size_t)(content_end - content_start);

    // Return if no escape sequences
    if (!has_escape) {
        l->tok_type = TOK_STRING_LIT;
        l->tok_end = l->curr;
        l->val.str.ptr = content_start;
        l->val.str.len = raw_len;
        return true;
    }

    if (!l->arena)
        return lex_error(l, LEXER_ER_NO_ARENA);

    char *dst = (char *)arena_alloc(l->arena, raw_len + 1);
    size_t out_len = 0;
    const char *p = content_start;

    while (p < content_end) {
        if (*p == '\\') {
            p++; // consume '\'
            uint32_t cp = 0;
            bool is_raw = false;
            if (!lexer_parse_escape(&p, content_end, &cp, &is_raw))
                return lex_error(l, LEXER_ER_INVALID_ESCAPE);
            if (is_raw) {
                dst[out_len++] = (char)(uint8_t)cp;
            } else {
                uint8_t enc[4];
                size_t n = utf8_encode(cp, enc);
                if (n == 0)
                    return lex_error(l, LEXER_ER_INVALID_ESCAPE);
                memcpy(dst + out_len, enc, n);
                out_len += n;
            }
        } else {
            dst[out_len++] = *p++;
        }
    }
    dst[out_len] = '\0';

    l->tok_type = TOK_STRING_LIT;
    l->tok_end = l->curr;
    l->val.str.ptr = dst;
    l->val.str.len = out_len;
    return true;
}

static bool lexer_lex_char(Lexer *l) {
    if (l->curr >= l->end || *l->curr == '\n')
        return lex_error(l, LEXER_ER_EMPTY_OR_UNTERMINATED_CHAR);
    if (*l->curr == '\'') {
        l->curr++; // consume closing '\'' of empty ''
        return lex_error(l, LEXER_ER_EMPTY_OR_UNTERMINATED_CHAR);
    }

    uint32_t cp = 0;
    if (*l->curr == '\\') {
        l->curr++; // consume '\'
        const char *p = l->curr;
        bool is_raw = false;
        if (!lexer_parse_escape(&p, l->end, &cp, &is_raw)) {
            while (l->curr < l->end && *l->curr != '\'' && *l->curr != '\n')
                l->curr++;
            if (l->curr < l->end && *l->curr == '\'')
                l->curr++;
            return lex_error(l, LEXER_ER_INVALID_ESCAPE);
        }
        l->curr = p;
    } else {
        size_t n =
            utf8_decode((const uint8_t *)l->curr, (const uint8_t *)l->end, &cp);
        if (n == 0) {
            l->curr++; // guarantee progress on bad byte
            return lex_error(l, LEXER_ER_INVALID_CHAR);
        }
        l->curr += n;
    }

    if (l->curr >= l->end || *l->curr != '\'') {
        while (l->curr < l->end && *l->curr != '\'' && *l->curr != '\n')
            l->curr++;
        if (l->curr < l->end && *l->curr == '\'')
            l->curr++;
        return lex_error(l, LEXER_ER_EXPECTED_CHAR_QUOTE);
    }

    l->curr++; // consume closing '\''
    l->tok_type = TOK_CHAR_LIT;
    l->tok_end = l->curr;
    l->val.ch = cp;
    return true;
}

SourceLocation lexer_loc(const Lexer *lexer, const char *pos) {
    SourceLocation loc = {.line = 1, .col = 1};
    if (!lexer || !lexer->source || !pos)
        return loc;
    if (pos < lexer->source)
        pos = lexer->source;
    if (pos > lexer->end)
        pos = lexer->end;

    for (const char *p = lexer->source; p < pos; p++) {
        uint8_t b = (uint8_t)*p;
        if (b == '\n') {
            loc.line++;
            loc.col = 1;
        } else if ((b & 0xC0) != 0x80) {
            // Count UTF-8 lead bytes only so columns match visual characters
            loc.col++;
        }
    }
    return loc;
}
