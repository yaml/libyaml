#include <yaml.h>

#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

/*
 * Test that a BOM at the start of a line does not move the first token to
 * column 1.
 */

static int
count_scalars(const char *input, yaml_encoding_t encoding)
{
    yaml_parser_t parser;
    yaml_event_t event;
    int scalars = 0;
    int done = 0;

    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_encoding(&parser, encoding);
    yaml_parser_set_input_string(&parser,
            (const unsigned char *)input, strlen(input));

    while (!done) {
        if (!yaml_parser_parse(&parser, &event)) {
            scalars = -1;
            break;
        }
        if (event.type == YAML_SCALAR_EVENT) scalars++;
        done = (event.type == YAML_STREAM_END_EVENT);
        yaml_event_delete(&event);
    }

    yaml_parser_delete(&parser);
    return scalars;
}

int
main(void)
{
    const char *start = "\xEF\xBB\xBF" "a: b\nc: d\n";
    const char *second = "a: b\n...\n\xEF\xBB\xBF" "---\nc: d\ne: f\n";

    assert(count_scalars(start, YAML_ANY_ENCODING) == 4);
    assert(count_scalars(start, YAML_UTF8_ENCODING) == 4);
    assert(count_scalars(second, YAML_ANY_ENCODING) == 6);
    printf("BOM tests: OK\n");
    return 0;
}
