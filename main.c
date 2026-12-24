#include <inttypes.h>
#include <stdio.h>

#include "arena.h"
#include "file_handle.h"
#include "lexer.h"

static const char *token_name(TokenType t) {
    switch (t) {
    case TOK_EOF:
        return "EOF";
    case TOK_ERROR:
        return "ERROR";
    case TOK_IDENT:
        return "IDENT";
    case TOK_INT_LIT:
        return "INT_LIT";
    case TOK_FLOAT_LIT:
        return "FLOAT_LIT";
    case TOK_CHAR_LIT:
        return "CHAR_LIT";
    case TOK_STRING_LIT:
        return "STRING_LIT";
    case TOK_ARROW:
        return "ARROW";
    case TOK_EQ:
        return "EQ";
    case TOK_NE:
        return "NE";
    case TOK_LE:
        return "LE";
    case TOK_GE:
        return "GE";
    case TOK_AND:
        return "AND";
    case TOK_OR:
        return "OR";
    case TOK_SHL:
        return "SHL";
    case TOK_SHR:
        return "SHR";
    case TOK_AT:
        return "AT";
    case TOK_UNDER:
        return "UNDER";
    case TOK_KW_FN:
        return "KW_FN";
    case TOK_KW_VAR:
        return "KW_VAR";
    case TOK_KW_CONST:
        return "KW_CONST";
    case TOK_KW_IF:
        return "KW_IF";
    case TOK_KW_ELSE:
        return "KW_ELSE";
    case TOK_KW_WHILE:
        return "KW_WHILE";
    case TOK_KW_RETURN:
        return "KW_RETURN";
    case TOK_KW_I32:
        return "KW_I32";
    case TOK_KW_U32:
        return "KW_U32";
    case TOK_KW_F64:
        return "KW_F64";
    case TOK_KW_BOOL:
        return "KW_BOOL";
    case TOK_KW_CHAR:
        return "KW_CHAR";
    case TOK_KW_STR:
        return "KW_STR";
    case TOK_KW_TRUE:
        return "KW_TRUE";
    case TOK_KW_FALSE:
        return "KW_FALSE";
    case TOK_KW_AS:
        return "KW_AS";
    default:
        return (t < 256) ? "ASCII" : "KEYWORD";
    }
}

int main(int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : "sample.sel";

    Arena a = {0};
    size_t len = 0;
    char *src = load_content_from_file(&a, path, &len);

    Lexer lex;
    lexer_init(&lex, &a, src, len);

    while (lexer_lex(&lex)) {
        SourceLocation loc = lexer_loc(&lex, lex.tok_start);
        int raw_len = (int)(lex.tok_end - lex.tok_start);

        if (lex.tok_type == TOK_ERROR) {
            fprintf(stderr, "%s:%" PRIu64 ":%" PRIu64 ": error: %s ('%.*s')\n",
                    path, loc.line, loc.col, lex.val.error_str, raw_len,
                    lex.tok_start);
            continue;
        }

        printf("%s:%" PRIu64 ":%" PRIu64 ": note: %-10s '%.*s'", path, loc.line,
               loc.col, token_name(lex.tok_type), raw_len, lex.tok_start);

        switch (lex.tok_type) {
        case TOK_INT_LIT:
            printf(" (uval=%" PRIu64 ")", lex.val.uval);
            break;
        case TOK_FLOAT_LIT:
            printf(" (dval=%g)", lex.val.dval);
            break;
        case TOK_CHAR_LIT:
            printf(" (cp=U+%04X)", lex.val.ch);
            break;
        case TOK_STRING_LIT:
            printf(" (str len=%zu \"%.*s\")", lex.val.str.len,
                   (int)lex.val.str.len, lex.val.str.ptr);
            break;
        default:
            break;
        }
        printf("\n");
    }

    SourceLocation eof_loc = lexer_loc(&lex, lex.tok_start);
    printf("%s:%" PRIu64 ":%" PRIu64 ": note: %s\n", path, eof_loc.line,
           eof_loc.col, token_name(lex.tok_type));

    arena_free(&a);
    return 0;
}
