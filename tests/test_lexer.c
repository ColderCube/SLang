#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#include "lexer.h"
#include "test_common.h"

static bool tok_text_eq(const Lexer *l, const char *s) {
    size_t len = strlen(s);
    return (size_t)(l->tok_end - l->tok_start) == len &&
           memcmp(l->tok_start, s, len) == 0;
}

// ============================================================================
// 1. Empty, Whitespace, CRLF, and Comments (including nested & unterminated)
// ============================================================================
static void test_empty_and_trivia(void) {
    Arena a = {0};
    Lexer l;

    // Empty input
    lexer_init(&l, &a, "", 0);
    EXPECT(!lexer_lex(&l));
    EXPECT(l.tok_type == TOK_EOF);

    // Whitespace + CRLF + line comment at EOF without trailing newline
    const char *src = " \t\r\n  // comment at eof with no newline";
    lexer_init(&l, &a, src, strlen(src));
    EXPECT(!lexer_lex(&l));
    EXPECT(l.tok_type == TOK_EOF);

    // Nested block comments
    const char *nested = "/* a /* b /* c */ d */ e */ 42";
    lexer_init(&l, &a, nested, strlen(nested));
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_INT_LIT);
    EXPECT(l.val.uval == 42);
    EXPECT(!lexer_lex(&l));
    EXPECT(l.tok_type == TOK_EOF);

    // Adversarial: unterminated nested block comment (must error, not hang!)
    const char *unterm = "/* outer /* inner */ still open";
    lexer_init(&l, &a, unterm, strlen(unterm));
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_ERROR);
    EXPECT(l.val.error_str != NULL);
    EXPECT(!lexer_lex(&l));
    EXPECT(l.tok_type == TOK_EOF);

    arena_free(&a);
}

// ============================================================================
// 2. Identifiers, `_`, and Keywords (including prefix overlap traps)
// ============================================================================
static void test_idents_and_keywords(void) {
    Arena a = {0};
    Lexer l;

    const char *src =
        "_ _x __ _1 fn1 iff returning i320 true_val as_ "
        "fn var const if else while do for break continue return defer "
        "import pub struct union enum type distinct "
        "void bool char str any i8 i16 i32 i64 isize u8 u16 u32 u64 usize "
        "f32 f64 true false null as";

    static const TokenType expected[] = {
        TOK_UNDER,      TOK_IDENT,      TOK_IDENT,       TOK_IDENT,
        TOK_IDENT,      TOK_IDENT,      TOK_IDENT,       TOK_IDENT,
        TOK_IDENT,      TOK_IDENT,      TOK_KW_FN,       TOK_KW_VAR,
        TOK_KW_CONST,   TOK_KW_IF,      TOK_KW_ELSE,     TOK_KW_WHILE,
        TOK_KW_DO,      TOK_KW_FOR,     TOK_KW_BREAK,    TOK_KW_CONTINUE,
        TOK_KW_RETURN,  TOK_KW_DEFER,   TOK_KW_IMPORT,   TOK_KW_PUB,
        TOK_KW_STRUCT,  TOK_KW_UNION,   TOK_KW_ENUM,     TOK_KW_TYPE,
        TOK_KW_DISTINCT,TOK_KW_VOID,    TOK_KW_BOOL,     TOK_KW_CHAR,
        TOK_KW_STR,     TOK_KW_ANY,     TOK_KW_I8,       TOK_KW_I16,
        TOK_KW_I32,     TOK_KW_I64,     TOK_KW_ISIZE,    TOK_KW_U8,
        TOK_KW_U16,     TOK_KW_U32,     TOK_KW_U64,      TOK_KW_USIZE,
        TOK_KW_F32,     TOK_KW_F64,     TOK_KW_TRUE,     TOK_KW_FALSE,
        TOK_KW_NULL,    TOK_KW_AS,
    };

    lexer_init(&l, &a, src, strlen(src));
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == expected[i]);
    }
    EXPECT(!lexer_lex(&l));
    EXPECT(l.tok_type == TOK_EOF);
    arena_free(&a);
}

// ============================================================================
// 3. Numbers: Valid Dec/Hex/Bin/Oct/Float & Range/Dot Traps
// ============================================================================
static void test_numbers_valid(void) {
    Arena a = {0};
    Lexer l;

    const char *src =
        "0 42 1_000_000 18446744073709551615 "
        "0xFF_00 0XFFFF_FFFF_FFFF_FFFF 0b1010_0101 0o755 "
        "3.14 0.0 1_000.25 1e5 2.5e-3 1E+10 100000000000000000000000.0";
    lexer_init(&l, &a, src, strlen(src));

    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 0);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 42);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 1000000);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == UINT64_MAX);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 0xFF00);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == UINT64_MAX);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 0xA5);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 0755);

    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && fabs(l.val.dval - 3.14) < 1e-9);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && l.val.dval == 0.0);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && fabs(l.val.dval - 1000.25) < 1e-9);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && fabs(l.val.dval - 1e5) < 1e-9);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && fabs(l.val.dval - 2.5e-3) < 1e-12);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && fabs(l.val.dval - 1e10) < 1.0);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_FLOAT_LIT && l.val.dval > 1e22);
    EXPECT(!lexer_lex(&l));

    // Range & method-on-int dot traps: `1..4` and `1.foo`
    const char *traps = "1..4 1.foo";
    lexer_init(&l, &a, traps, strlen(traps));
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 1);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_DOT);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_DOT);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 4);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 1);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_DOT);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_IDENT && tok_text_eq(&l, "foo"));
    EXPECT(!lexer_lex(&l));

    arena_free(&a);
}

// ============================================================================
// 4. Numbers: Adversarial Invalid / Overflow Cases
// ============================================================================
static void test_numbers_adversarial(void) {
    Arena a = {0};
    Lexer l;

    static const char *bad_nums[] = {
        "18446744073709551616",       // UINT64_MAX + 1
        "0x1_0000_0000_0000_0000",    // hex overflow
        "0x",                         // bare prefix
        "0x_",                        // prefix + underscore only
        "0b",                         // bare binary
        "0o",                         // bare octal
        "0b102",                      // invalid binary digit
        "0o789",                      // invalid octal digit
        "0x12G",                      // invalid hex digit
        "123abc",                     // trailing ident on decimal int
        "3.14xyz",                    // trailing ident on float
        "1e",                         // missing exponent
        "1e+",                        // missing exponent after sign
        "1e-",                        // missing exponent after sign
    };

    for (size_t i = 0; i < sizeof(bad_nums) / sizeof(bad_nums[0]); i++) {
        lexer_init(&l, &a, bad_nums[i], strlen(bad_nums[i]));
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == TOK_ERROR);
        EXPECT(l.val.error_str != NULL);
        // Must consume the whole bad token (next is EOF, no infinite loop!)
        EXPECT(!lexer_lex(&l));
        EXPECT(l.tok_type == TOK_EOF);
    }

    arena_free(&a);
}

// ============================================================================
// 5. Strings: Fast Path, Escapes, UTF-8, Embedded NUL, and Adversarial Errors
// ============================================================================
static void test_strings(void) {
    Arena a = {0};
    Lexer l;

    // Empty & plain string (zero-allocation direct slice into source!)
    const char *plain = "\"\" \"plain utf8: é🚀\"";
    lexer_init(&l, &a, plain, strlen(plain));
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_STRING_LIT);
    EXPECT(l.val.str.len == 0);

    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_STRING_LIT);
    EXPECT(l.val.str.ptr >= plain && l.val.str.ptr < plain + strlen(plain));
    EXPECT(l.val.str.len == strlen("plain utf8: é🚀"));

    // Escapes including embedded \0, \xFF, \u{1F680}
    const char *esc = "\"\\n\\r\\t\\0\\\\\\'\\\"\\x41\\xFF\\u{00E9}\\u{1F680}\"";
    lexer_init(&l, &a, esc, strlen(esc));
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_STRING_LIT);
    static const uint8_t want[] = {
        '\n', '\r', '\t', '\0', '\\', '\'', '"', 0x41, 0xFF,
        0xC3, 0xA9,             // U+00E9 ('é')
        0xF0, 0x9F, 0x9A, 0x80, // U+1F680 ('🚀')
    };
    EXPECT(l.val.str.len == sizeof(want));
    if (l.val.str.len == sizeof(want)) {
        EXPECT(memcmp(l.val.str.ptr, want, sizeof(want)) == 0);
    }

    // Adversarial bad strings
    static const char *bad_strs[] = {
        "\"unterminated",
        "\"line1\nline2\"",
        "\"trailing \\",
        "\"bad \\q\"",
        "\"bad \\x4\"",
        "\"bad \\xZZ\"",
        "\"bad \\u{}\"",
        "\"bad \\u{D800}\"",      // UTF-16 surrogate
        "\"bad \\u{110000}\"",    // > U+10FFFF
        "\"bad \\u{1234567}\"",   // > 6 hex digits
    };
    for (size_t i = 0; i < sizeof(bad_strs) / sizeof(bad_strs[0]); i++) {
        lexer_init(&l, &a, bad_strs[i], strlen(bad_strs[i]));
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == TOK_ERROR);
    }

    // Adversarial: escaped string with NULL arena must error cleanly (no crash!)
    const char *need_arena = "\"hello\\n\"";
    lexer_init(&l, NULL, need_arena, strlen(need_arena));
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_ERROR);

    arena_free(&a);
}

// ============================================================================
// 6. Char Literals: ASCII, Escapes, UTF-8, and Adversarial Errors + Recovery
// ============================================================================
static void test_chars(void) {
    Arena a = {0};
    Lexer l;

    const char *good = "'A' '\\n' '\\0' '\\'' '\\\\' '\\x7F' 'é' '🚀' '\\u{1F680}'";
    static const uint32_t expected_cp[] = {
        'A', '\n', '\0', '\'', '\\', 0x7F, 0x00E9, 0x1F680, 0x1F680
    };
    lexer_init(&l, &a, good, strlen(good));
    for (size_t i = 0; i < sizeof(expected_cp) / sizeof(expected_cp[0]); i++) {
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == TOK_CHAR_LIT);
        EXPECT(l.val.ch == expected_cp[i]);
    }
    EXPECT(!lexer_lex(&l));

    // Adversarial: bad char literals
    static const char *bad_chars[] = {
        "''",                   // empty
        "'",                    // EOF
        "'\n'",                 // newline
        "'ab'",                 // multi-char
        "'\\q'",                // invalid escape
        "'\xC0\x80'",           // overlong UTF-8
        "'\xED\xA0\x80'",       // UTF-16 surrogate in UTF-8
        "'\xF4\x90\x80\x80'",   // > U+10FFFF
    };
    for (size_t i = 0; i < sizeof(bad_chars) / sizeof(bad_chars[0]); i++) {
        lexer_init(&l, &a, bad_chars[i], strlen(bad_chars[i]));
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == TOK_ERROR);
    }

    // Recovery check: `'ab' 99` -> ERROR then INT_LIT(99)
    const char *rec = "'ab' 99";
    lexer_init(&l, &a, rec, strlen(rec));
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_ERROR);
    ASSERT(lexer_lex(&l)); EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 99);
    EXPECT(!lexer_lex(&l));

    arena_free(&a);
}

// ============================================================================
// 7. Operators (Maximal Munch) & Illegal Characters (Progress Guarantee)
// ============================================================================
static void test_operators_and_illegal_chars(void) {
    Arena a = {0};
    Lexer l;

    // Tightly packed operators with no spaces
    const char *ops = "a->b===c!=d<=e>=f&&g||h<<i>>j/k//comment\nl/*c*/m@n";
    static const TokenType want[] = {
        TOK_IDENT, TOK_ARROW, TOK_IDENT, TOK_EQ, TOK_ASSIGN, TOK_IDENT,
        TOK_NE, TOK_IDENT, TOK_LE, TOK_IDENT, TOK_GE, TOK_IDENT,
        TOK_AND, TOK_IDENT, TOK_OR, TOK_IDENT, TOK_SHL, TOK_IDENT,
        TOK_SHR, TOK_IDENT, TOK_SLASH, TOK_IDENT, TOK_IDENT,
        TOK_IDENT, TOK_AT, TOK_IDENT,
    };
    lexer_init(&l, &a, ops, strlen(ops));
    for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == want[i]);
    }
    EXPECT(!lexer_lex(&l));

    // Illegal characters must emit TOK_ERROR and keep making progress!
    const char *bad = "$ ` ? \\ \xFF 7";
    lexer_init(&l, &a, bad, strlen(bad));
    for (int i = 0; i < 5; i++) {
        ASSERT(lexer_lex(&l));
        EXPECT(l.tok_type == TOK_ERROR);
    }
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_INT_LIT && l.val.uval == 7);
    EXPECT(!lexer_lex(&l));

    arena_free(&a);
}

// ============================================================================
// 8. lexer_unget & UTF-8-Aware lexer_loc
// ============================================================================
static void test_unget_and_loc(void) {
    Arena a = {0};
    Lexer l;

    const char *src = "fn\né;🚀!";
    lexer_init(&l, &a, src, strlen(src));

    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_KW_FN);
    SourceLocation loc1 = lexer_loc(&l, l.tok_start);
    EXPECT(loc1.line == 1 && loc1.col == 1);

    // Unget once succeeds; double unget fails
    EXPECT(lexer_unget(&l));
    EXPECT(!lexer_unget(&l));

    // Next lex returns the exact same token again
    ASSERT(lexer_lex(&l));
    EXPECT(l.tok_type == TOK_KW_FN);

    // Check UTF-8 visual column after 'é' (2 bytes) on line 2
    const char *semi = strchr(src, ';');
    SourceLocation loc_semi = lexer_loc(&l, semi);
    EXPECT(loc_semi.line == 2 && loc_semi.col == 2); // 'é' is col 1, ';' is col 2

    const char *bang = strchr(src, '!');
    SourceLocation loc_bang = lexer_loc(&l, bang);
    EXPECT(loc_bang.line == 2 && loc_bang.col == 4); // ';' col 2, '🚀' col 3, '!' col 4

    arena_free(&a);
}

// ============================================================================
// 9. ASan Torture Test: Exact-Size Non-NUL-Terminated Heap Buffers!
// ============================================================================
static void test_non_nul_terminated_buffers(void) {
    Arena a = {0};
    static const char *cases[] = {
        "ident", "12345", "3.14", "0xFF", "//eof", "/*eof",
        "\"eof", "'a", "-", "<", ">", "=", "!", "&", "|", "/",
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        size_t len = strlen(cases[i]);
        char *buf = (char *)malloc(len); // Exact size, NO NUL terminator!
        ASSERT(buf != NULL);
        memcpy(buf, cases[i], len);

        Lexer l;
        lexer_init(&l, &a, buf, len);
        int guard = 0;
        while (lexer_lex(&l)) {
            ASSERT(++guard < 16); // Prove zero infinite loops!
        }
        EXPECT(l.tok_type == TOK_EOF);
        free(buf);
    }

    arena_free(&a);
}

int main(void) {
    RUN_TEST(test_empty_and_trivia);
    RUN_TEST(test_idents_and_keywords);
    RUN_TEST(test_numbers_valid);
    RUN_TEST(test_numbers_adversarial);
    RUN_TEST(test_strings);
    RUN_TEST(test_chars);
    RUN_TEST(test_operators_and_illegal_chars);
    RUN_TEST(test_unget_and_loc);
    RUN_TEST(test_non_nul_terminated_buffers);

    TEST_SUMMARY();
}
