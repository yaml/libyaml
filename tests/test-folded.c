#include <yaml.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

/*
 * Test that the emitter does not wrap more-indented lines of folded scalars.
 * Line breaks around lines that start with white space are not folded when
 * the scalar is read back, so a break inserted there changes the value.
 */

static int
emit_folded(const char *value, int width,
        unsigned char *output, size_t size, size_t *written)
{
    yaml_emitter_t emitter;
    yaml_event_t event;
    int ok;

    assert(yaml_emitter_initialize(&emitter));
    yaml_emitter_set_output_string(&emitter, output, size, written);
    yaml_emitter_set_width(&emitter, width);

    ok = yaml_stream_start_event_initialize(&event, YAML_UTF8_ENCODING)
        && yaml_emitter_emit(&emitter, &event)
        && yaml_document_start_event_initialize(&event, NULL, NULL, NULL, 1)
        && yaml_emitter_emit(&emitter, &event)
        && yaml_scalar_event_initialize(&event, NULL, NULL,
                (const yaml_char_t *)value, -1, 1, 1,
                YAML_FOLDED_SCALAR_STYLE)
        && yaml_emitter_emit(&emitter, &event)
        && yaml_document_end_event_initialize(&event, 1)
        && yaml_emitter_emit(&emitter, &event)
        && yaml_stream_end_event_initialize(&event)
        && yaml_emitter_emit(&emitter, &event);

    yaml_emitter_delete(&emitter);
    return ok;
}

static void
parse_scalar(const unsigned char *input, size_t length,
        char *value, size_t size)
{
    yaml_parser_t parser;
    yaml_event_t event;
    int done = 0;
    int found = 0;

    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser, input, length);

    while (!done) {
        assert(yaml_parser_parse(&parser, &event));
        if (event.type == YAML_SCALAR_EVENT) {
            assert(!found);
            assert(event.data.scalar.length < size);
            memcpy(value, event.data.scalar.value, event.data.scalar.length);
            value[event.data.scalar.length] = '\0';
            found = 1;
        }
        done = (event.type == YAML_STREAM_END_EVENT);
        yaml_event_delete(&event);
    }

    yaml_parser_delete(&parser);
    assert(found);
}

int
main(void)
{
    const char *value =
        "folded text that is longer than the width\n"
        "  more-indented text that is longer than the width\n"
        "last line\n";
    unsigned char output[1024];
    size_t written = 0;
    char result[1024];

    printf("Folded scalar with a more-indented line, width 20 ... ");
    fflush(stdout);

    assert(emit_folded(value, 20, output, sizeof(output) - 1, &written));
    output[written] = '\0';
    parse_scalar(output, written, result, sizeof(result));

    if (strcmp(result, value) != 0) {
        printf("FAILED\nEmitted:\n%s", (char *)output);
        return 1;
    }

    /* Ordinary lines are still wrapped at the requested width. */
    assert(!strstr((char *)output,
                "folded text that is longer than the width"));

    printf("OK\n");

    return 0;
}
