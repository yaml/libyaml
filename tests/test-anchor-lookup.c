#include <yaml.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

/*
 * Anchor lookup must stay correct (and duplicate/undefined detection
 * must keep working) for documents with far more anchors than the
 * loader's linear-scan threshold.  See issue #359.
 */

#define ANCHOR_COUNT 5000

static char *
build_document(int duplicate, int undefined, size_t *length)
{
    /* "- &a<i> v<i>\n" per anchor, then aliases to the first, middle
     * and last anchor, optionally followed by a duplicate anchor or
     * an undefined alias. */
    size_t capacity = (size_t)ANCHOR_COUNT * 24 + 256;
    char *input = (char *)malloc(capacity);
    size_t used = 0;
    int i;

    assert(input);
    for (i = 0; i < ANCHOR_COUNT; i++)
        used += (size_t)snprintf(input + used, capacity - used,
                "- &a%d v%d\n", i, i);
    used += (size_t)snprintf(input + used, capacity - used,
            "- *a0\n- *a%d\n- *a%d\n",
            ANCHOR_COUNT / 2, ANCHOR_COUNT - 1);
    if (duplicate)
        used += (size_t)snprintf(input + used, capacity - used,
                "- &a%d dup\n", ANCHOR_COUNT - 1);
    if (undefined)
        used += (size_t)snprintf(input + used, capacity - used,
                "- *no-such-anchor\n");
    *length = used;
    return input;
}

static int
load_string(yaml_parser_t *parser, const char *input, size_t length,
        yaml_document_t *document)
{
    yaml_parser_set_input_string(parser,
            (const unsigned char *)input, length);
    return yaml_parser_load(parser, document);
}

int
main(void)
{
    yaml_parser_t parser;
    yaml_document_t document;
    yaml_node_t *root, *item;
    char *input;
    size_t length;
    char expected[32];

    /* Many anchors: aliases resolve to the anchored nodes. */
    printf("Test 1: %d anchors, aliases resolve ... ", ANCHOR_COUNT);
    fflush(stdout);
    input = build_document(0, 0, &length);
    assert(yaml_parser_initialize(&parser));
    assert(load_string(&parser, input, length, &document));
    root = yaml_document_get_root_node(&document);
    assert(root && root->type == YAML_SEQUENCE_NODE);
    assert(root->data.sequence.items.top
            - root->data.sequence.items.start == ANCHOR_COUNT + 3);
    /* The three trailing aliases point at v0, v2500 and v4999. */
    item = yaml_document_get_node(&document,
            root->data.sequence.items.start[ANCHOR_COUNT]);
    assert(item && strcmp((char *)item->data.scalar.value, "v0") == 0);
    snprintf(expected, sizeof(expected), "v%d", ANCHOR_COUNT / 2);
    item = yaml_document_get_node(&document,
            root->data.sequence.items.start[ANCHOR_COUNT + 1]);
    assert(item && strcmp((char *)item->data.scalar.value, expected) == 0);
    snprintf(expected, sizeof(expected), "v%d", ANCHOR_COUNT - 1);
    item = yaml_document_get_node(&document,
            root->data.sequence.items.start[ANCHOR_COUNT + 2]);
    assert(item && strcmp((char *)item->data.scalar.value, expected) == 0);
    yaml_document_delete(&document);
    yaml_parser_delete(&parser);
    free(input);
    printf("OK\n");

    /* Duplicate anchor past the index threshold is still rejected. */
    printf("Test 2: duplicate anchor rejected ... ");
    fflush(stdout);
    input = build_document(1, 0, &length);
    assert(yaml_parser_initialize(&parser));
    assert(!load_string(&parser, input, length, &document));
    assert(parser.error == YAML_COMPOSER_ERROR);
    yaml_document_delete(&document);
    yaml_parser_delete(&parser);
    free(input);
    printf("OK\n");

    /* Undefined alias is still rejected. */
    printf("Test 3: undefined alias rejected ... ");
    fflush(stdout);
    input = build_document(0, 1, &length);
    assert(yaml_parser_initialize(&parser));
    assert(!load_string(&parser, input, length, &document));
    assert(parser.error == YAML_COMPOSER_ERROR);
    yaml_document_delete(&document);
    yaml_parser_delete(&parser);
    free(input);
    printf("OK\n");

    /* Anchors do not leak into the next document of the same stream. */
    printf("Test 4: anchors reset between documents ... ");
    fflush(stdout);
    {
        const char *two_docs =
            "---\n- &x one\n- *x\n---\n- &x two\n- *x\n";
        assert(yaml_parser_initialize(&parser));
        yaml_parser_set_input_string(&parser,
                (const unsigned char *)two_docs, strlen(two_docs));
        assert(yaml_parser_load(&parser, &document));
        yaml_document_delete(&document);
        assert(yaml_parser_load(&parser, &document));
        root = yaml_document_get_root_node(&document);
        assert(root && root->type == YAML_SEQUENCE_NODE);
        item = yaml_document_get_node(&document,
                root->data.sequence.items.start[1]);
        assert(item && strcmp((char *)item->data.scalar.value, "two") == 0);
        yaml_document_delete(&document);
        yaml_parser_delete(&parser);
    }
    printf("OK\n");

    return 0;
}
