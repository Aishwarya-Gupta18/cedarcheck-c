#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SOURCE_BYTES (16u * 1024u * 1024u)
#define MAX_TOKENS 1000000u

typedef enum {
    TOKEN_IDENTIFIER,
    TOKEN_STRING,
    TOKEN_OTHER
} TokenKind;

typedef struct {
    const char *text;
    size_t length;
    size_t line;
    TokenKind kind;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

static void print_usage(void) {
    puts("CedarCheck - a small, beginner-focused C source safety checker\n");
    puts("Usage: cedarcheck FILE [FILE ...]");
    puts("       cedarcheck --help");
    puts("\nScans C source/header files for a focused set of risky calls.");
    puts("Exit status: 0 = no findings, 1 = findings, 2 = usage or file error.");
}

static int token_is(const Token *token, const char *text) {
    size_t length = strlen(text);
    return token->length == length && memcmp(token->text, text, length) == 0;
}

static int push_token(TokenList *tokens, Token token, char *error, size_t error_size) {
    Token *grown;
    size_t next_capacity;

    if (tokens->count >= MAX_TOKENS) {
        snprintf(error, error_size, "source has more than %u tokens", MAX_TOKENS);
        return 0;
    }
    if (tokens->count == tokens->capacity) {
        next_capacity = tokens->capacity == 0 ? 256 : tokens->capacity * 2;
        if (next_capacity > MAX_TOKENS) {
            next_capacity = MAX_TOKENS;
        }
        grown = (Token *)realloc(tokens->items, next_capacity * sizeof(*tokens->items));
        if (grown == NULL) {
            snprintf(error, error_size, "out of memory while tokenizing source");
            return 0;
        }
        tokens->items = grown;
        tokens->capacity = next_capacity;
    }
    tokens->items[tokens->count++] = token;
    return 1;
}

static int lex_source(const char *source, size_t length, TokenList *tokens,
                      char *error, size_t error_size) {
    size_t i = 0;
    size_t line = 1;

    while (i < length) {
        unsigned char ch = (unsigned char)source[i];
        Token token;

        if (isspace(ch)) {
            if (ch == '\n') {
                ++line;
            }
            ++i;
            continue;
        }

        if (source[i] == '/' && i + 1 < length && source[i + 1] == '/') {
            i += 2;
            while (i < length && source[i] != '\n') {
                ++i;
            }
            continue;
        }
        if (source[i] == '/' && i + 1 < length && source[i + 1] == '*') {
            size_t start_line = line;
            i += 2;
            while (i + 1 < length && !(source[i] == '*' && source[i + 1] == '/')) {
                if (source[i] == '\n') {
                    ++line;
                }
                ++i;
            }
            if (i + 1 >= length) {
                snprintf(error, error_size, "unterminated block comment starting on line %zu", start_line);
                return 0;
            }
            i += 2;
            continue;
        }

        if (isalpha(ch) || ch == '_') {
            size_t start = i++;
            while (i < length && (isalnum((unsigned char)source[i]) || source[i] == '_')) {
                ++i;
            }
            token.text = source + start;
            token.length = i - start;
            token.line = line;
            token.kind = TOKEN_IDENTIFIER;
            if (!push_token(tokens, token, error, error_size)) {
                return 0;
            }
            continue;
        }

        if (source[i] == '"') {
            size_t start = i++;
            size_t start_line = line;
            int closed = 0;
            while (i < length) {
                if (source[i] == '\\') {
                    if (i + 1 < length && source[i + 1] == '\n') {
                        ++line;
                    }
                    i += (i + 1 < length) ? 2 : 1;
                    continue;
                }
                if (source[i] == '"') {
                    ++i;
                    closed = 1;
                    break;
                }
                if (source[i] == '\n') {
                    snprintf(error, error_size, "newline inside string literal starting on line %zu", start_line);
                    return 0;
                }
                ++i;
            }
            if (!closed) {
                snprintf(error, error_size, "unterminated string literal starting on line %zu", start_line);
                return 0;
            }
            token.text = source + start;
            token.length = i - start;
            token.line = start_line;
            token.kind = TOKEN_STRING;
            if (!push_token(tokens, token, error, error_size)) {
                return 0;
            }
            continue;
        }

        if (source[i] == '\'') {
            size_t start_line = line;
            int closed = 0;
            ++i;
            while (i < length) {
                if (source[i] == '\\') {
                    if (i + 1 < length && source[i + 1] == '\n') {
                        ++line;
                    }
                    i += (i + 1 < length) ? 2 : 1;
                    continue;
                }
                if (source[i] == '\'') {
                    ++i;
                    closed = 1;
                    break;
                }
                if (source[i] == '\n') {
                    snprintf(error, error_size, "newline inside character literal starting on line %zu", start_line);
                    return 0;
                }
                ++i;
            }
            if (!closed) {
                snprintf(error, error_size, "unterminated character literal starting on line %zu", start_line);
                return 0;
            }
            continue;
        }

        token.text = source + i;
        token.length = 1;
        token.line = line;
        token.kind = TOKEN_OTHER;
        ++i;
        if (!push_token(tokens, token, error, error_size)) {
            return 0;
        }
    }
    return 1;
}

static char *read_source(const char *path, size_t *length_out, char *error, size_t error_size) {
    FILE *file = fopen(path, "rb");
    size_t capacity = 8192;
    size_t length = 0;
    char *source;

    if (file == NULL) {
        snprintf(error, error_size, "cannot open file: %s", strerror(errno));
        return NULL;
    }
    source = (char *)malloc(capacity + 1);
    if (source == NULL) {
        fclose(file);
        snprintf(error, error_size, "out of memory while reading file");
        return NULL;
    }

    for (;;) {
        size_t bytes_read;
        if (length == capacity) {
            size_t next_capacity;
            char *grown;
            if (capacity > MAX_SOURCE_BYTES / 2) {
                next_capacity = MAX_SOURCE_BYTES + 1;
            } else {
                next_capacity = capacity * 2;
            }
            if (next_capacity <= capacity) {
                free(source);
                fclose(file);
                snprintf(error, error_size, "source is larger than the %u-byte limit", MAX_SOURCE_BYTES);
                return NULL;
            }
            grown = (char *)realloc(source, next_capacity + 1);
            if (grown == NULL) {
                free(source);
                fclose(file);
                snprintf(error, error_size, "out of memory while reading file");
                return NULL;
            }
            source = grown;
            capacity = next_capacity;
        }
        bytes_read = fread(source + length, 1, capacity - length, file);
        length += bytes_read;
        if (length > MAX_SOURCE_BYTES) {
            free(source);
            fclose(file);
            snprintf(error, error_size, "source is larger than the %u-byte limit", MAX_SOURCE_BYTES);
            return NULL;
        }
        if (bytes_read == 0) {
            if (ferror(file)) {
                free(source);
                fclose(file);
                snprintf(error, error_size, "error while reading file");
                return NULL;
            }
            break;
        }
    }
    fclose(file);
    source[length] = '\0';
    *length_out = length;
    return source;
}

static int first_argument(const TokenList *tokens, size_t open_index,
                          size_t wanted, const Token **result) {
    size_t i;
    size_t argument = 0;
    size_t first = 0;
    int have_first = 0;
    int parens = 0;
    int brackets = 0;
    int braces = 0;

    for (i = open_index + 1; i < tokens->count; ++i) {
        const Token *token = &tokens->items[i];
        if (token_is(token, "(")) {
            ++parens;
        } else if (token_is(token, ")")) {
            if (parens == 0 && brackets == 0 && braces == 0) {
                if (argument == wanted && have_first) {
                    *result = &tokens->items[first];
                    return 1;
                }
                return 0;
            }
            if (parens > 0) {
                --parens;
            }
        } else if (token_is(token, "[")) {
            ++brackets;
        } else if (token_is(token, "]")) {
            if (brackets > 0) {
                --brackets;
            }
        } else if (token_is(token, "{")) {
            ++braces;
        } else if (token_is(token, "}")) {
            if (braces > 0) {
                --braces;
            }
        } else if (token_is(token, ",") && parens == 0 && brackets == 0 && braces == 0) {
            if (argument == wanted && have_first) {
                *result = &tokens->items[first];
                return 1;
            }
            ++argument;
            have_first = 0;
            continue;
        }
        if (!have_first) {
            first = i;
            have_first = 1;
        }
    }
    return 0;
}

static int scanf_format_has_unbounded_string(const Token *format) {
    size_t i = 1;
    size_t end = format->length > 1 ? format->length - 1 : 1;

    while (i < end) {
        int suppressed = 0;
        int has_width = 0;
        int allocated = 0;
        char conversion;

        if (format->text[i] == '\\') {
            i += (i + 1 < end) ? 2 : 1;
            continue;
        }
        if (format->text[i] != '%') {
            ++i;
            continue;
        }
        ++i;
        if (i >= end) {
            break;
        }
        if (format->text[i] == '%') {
            ++i;
            continue;
        }
        if (format->text[i] == '*') {
            suppressed = 1;
            ++i;
        }
        while (i < end && isdigit((unsigned char)format->text[i])) {
            has_width = 1;
            ++i;
        }
        while (i < end && strchr("hljztLq", format->text[i]) != NULL) {
            ++i;
        }
        if (i < end && format->text[i] == 'm') {
            allocated = 1;
            ++i;
        }
        if (i >= end) {
            break;
        }
        conversion = format->text[i++];
        if ((conversion == 's' || conversion == '[') && !has_width && !suppressed && !allocated) {
            return 1;
        }
        if (conversion == '[') {
            if (i < end && format->text[i] == '^') {
                ++i;
            }
            if (i < end && format->text[i] == ']') {
                ++i;
            }
            while (i < end && format->text[i] != ']') {
                if (format->text[i] == '\\' && i + 1 < end) {
                    i += 2;
                } else {
                    ++i;
                }
            }
            if (i < end) {
                ++i;
            }
        }
    }
    return 0;
}

static size_t scanf_format_argument(const Token *function) {
    if (token_is(function, "scanf")) {
        return 0;
    }
    return 1; /* fscanf, sscanf, vfscanf, and vsscanf take the format second. */
}

static int format_argument_index(const Token *function, size_t *index_out) {
    if (token_is(function, "printf") || token_is(function, "vprintf")) {
        *index_out = 0;
        return 1;
    }
    if (token_is(function, "fprintf") || token_is(function, "vfprintf") ||
        token_is(function, "fscanf") || token_is(function, "sscanf") ||
        token_is(function, "vfscanf") || token_is(function, "vsscanf") ||
        token_is(function, "sprintf") || token_is(function, "snprintf") ||
        token_is(function, "vsprintf") || token_is(function, "vsnprintf")) {
        *index_out = 1;
        return 1;
    }
    return 0;
}

static void print_finding(const char *path, size_t line, const char *code,
                          const char *summary, const char *suggestion) {
    printf("%s:%zu: warning [%s] %s\n", path, line, code, summary);
    printf("  Safer next step: %s\n", suggestion);
}

static int is_scan_function(const Token *function) {
    return token_is(function, "scanf") || token_is(function, "fscanf") ||
           token_is(function, "sscanf") || token_is(function, "vfscanf") ||
           token_is(function, "vsscanf");
}

static int is_format_function(const Token *function) {
    size_t ignored;
    return format_argument_index(function, &ignored);
}

static int analyze_file(const char *path, size_t *finding_total) {
    char error[256];
    char *source;
    size_t source_length = 0;
    TokenList tokens = {0};
    size_t file_findings = 0;
    size_t i;

    source = read_source(path, &source_length, error, sizeof(error));
    if (source == NULL) {
        fprintf(stderr, "cedarcheck: %s: %s\n", path, error);
        return 0;
    }
    if (!lex_source(source, source_length, &tokens, error, sizeof(error))) {
        fprintf(stderr, "cedarcheck: %s: %s\n", path, error);
        free(tokens.items);
        free(source);
        return 0;
    }

    for (i = 0; i + 1 < tokens.count; ++i) {
        const Token *function = &tokens.items[i];
        const Token *open = &tokens.items[i + 1];
        const Token *format = NULL;
        size_t format_index;

        if (function->kind != TOKEN_IDENTIFIER || !token_is(open, "(")) {
            continue;
        }

        if (token_is(function, "gets")) {
            print_finding(path, function->line, "C001", "gets() cannot limit how much input is written.",
                          "use fgets(buffer, sizeof buffer, stdin) and handle its newline.");
            ++file_findings;
        } else if (token_is(function, "strcpy") || token_is(function, "strcat")) {
            print_finding(path, function->line, "C002", "this string copy/append call does not know the destination capacity.",
                          "track the destination size and use a bounded operation with a checked remaining length.");
            ++file_findings;
        } else if (token_is(function, "sprintf")) {
            print_finding(path, function->line, "C003", "sprintf() can write past the destination buffer.",
                          "use snprintf() with the actual destination capacity and check its return value.");
            ++file_findings;
        } else if (token_is(function, "system")) {
            print_finding(path, function->line, "C006", "system() sends a command string to a shell.",
                          "prefer a library function; never build a shell command from untrusted input.");
            ++file_findings;
        }

        if (is_scan_function(function)) {
            size_t scan_format_index = scanf_format_argument(function);
            if (first_argument(&tokens, i + 1, scan_format_index, &format) &&
                format->kind == TOKEN_STRING && scanf_format_has_unbounded_string(format)) {
                print_finding(path, function->line, "C004", "scanf format has %s or %[ without a field width.",
                              "add a width smaller than the destination capacity, or read a line with fgets().");
                ++file_findings;
            }
        }

        if (is_format_function(function) && format_argument_index(function, &format_index) &&
            first_argument(&tokens, i + 1, format_index, &format) && format->kind != TOKEN_STRING) {
            print_finding(path, function->line, "C005", "the format argument is not a string literal.",
                          "if the value is user data, pass it as data, for example printf(\"%s\", value).");
            ++file_findings;
        }
    }

    if (file_findings == 0) {
        printf("%s: no CedarCheck findings.\n", path);
    } else {
        printf("%s: %zu warning(s).\n", path, file_findings);
    }
    *finding_total += file_findings;
    free(tokens.items);
    free(source);
    return 1;
}

int main(int argc, char **argv) {
    int first_file = 1;
    int file_errors = 0;
    size_t finding_total = 0;
    int i;

    if (argc == 1 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_usage();
        return 0;
    }
    if (strcmp(argv[1], "--") == 0) {
        first_file = 2;
    }
    if (first_file >= argc) {
        print_usage();
        return 2;
    }

    for (i = first_file; i < argc; ++i) {
        if (!analyze_file(argv[i], &finding_total)) {
            ++file_errors;
        }
    }

    if (file_errors > 0) {
        fprintf(stderr, "cedarcheck: %d file error(s); %zu warning(s).\n", file_errors, finding_total);
        return 2;
    }
    if (finding_total > 0) {
        printf("\nCedarCheck found %zu warning(s). Review each one in context.\n", finding_total);
        return 1;
    }
    return 0;
}
