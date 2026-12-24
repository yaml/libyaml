#include <yaml.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

/*
 * Test that URI escape sequences in tag URIs are validated: an escape must
 * not introduce a character that is not allowed in the input stream (NUL,
 * other control characters, overlong encodings, surrogates or values beyond
 * U+10FFFF).
 */

static char *
parse_scalar_tag(const char *input, size_t length)
{
    yaml_parser_t parser;
    yaml_event_t event;
    char *tag = NULL;

    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser,
            (const unsigned char *)input, length);

    for (;;) {
        if (!yaml_parser_parse(&parser, &event)) {
            yaml_parser_delete(&parser);
            return NULL;
        }
        if (event.type == YAML_SCALAR_EVENT) {
            if (event.data.scalar.tag) {
                size_t size = strlen((char *)event.data.scalar.tag) + 1;
                tag = (char *)malloc(size);
                assert(tag);
                memcpy(tag, event.data.scalar.tag, size);
            }
            yaml_event_delete(&event);
            break;
        }
        if (event.type == YAML_STREAM_END_EVENT) {
            yaml_event_delete(&event);
            break;
        }
        yaml_event_delete(&event);
    }

    yaml_parser_delete(&parser);
    return tag;
}

static void
check_accepted(const char *title, const char *input, const char *expected)
{
    char *tag;

    printf("Test accepted: %s ... ", title);
    fflush(stdout);
    tag = parse_scalar_tag(input, strlen(input));
    assert(tag);
    assert(strcmp(tag, expected) == 0);
    printf("OK\n");
    free(tag);
}

static void
check_rejected(const char *title, const char *input)
{
    char *tag;

    printf("Test rejected: %s ... ", title);
    fflush(stdout);
    tag = parse_scalar_tag(input, strlen(input));
    assert(tag == NULL);
    printf("OK (rejected)\n");
}

int
main(void)
{
    /* Valid escape sequences must still be accepted and decoded. */
    check_accepted("plain verbatim tag",
            "!<tag:yaml.org,2002:str> foo", "tag:yaml.org,2002:str");
    check_accepted("2-byte escape",
            "!<tag:%C3%A9> foo", "tag:\xC3\xA9");
    check_accepted("3-byte escape",
            "!<tag:%E2%82%AC> foo", "tag:\xE2\x82\xAC");
    check_accepted("4-byte escape",
            "!<tag:%F0%9F%98%80> foo", "tag:\xF0\x9F\x98\x80");
    check_accepted("escaped prefix in %TAG directive",
            "%TAG !e! tag:%C3%A9:\n--- !e!x foo", "tag:\xC3\xA9:x");

    /* Escapes that decode to a disallowed character must be rejected. */
    check_rejected("escaped NUL",
            "!<tag:%00abc> foo");
    check_rejected("escaped control character",
            "!<tag:%01> foo");
    check_rejected("escaped DEL",
            "!<tag:%7F> foo");
    check_rejected("overlong encoding",
            "!<tag:%C0%80> foo");
    check_rejected("surrogate code point",
            "!<tag:%ED%A0%80> foo");
    check_rejected("value beyond U+10FFFF",
            "!<tag:%F4%90%80%80> foo");
    check_rejected("escaped NUL in %TAG directive prefix",
            "%TAG !e! tag:%00evil:\n--- !e!x foo");
    check_rejected("incomplete escape sequence",
            "!<tag:%C3> foo");

    return 0;
}
