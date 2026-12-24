/*
 * Copyright (C) 2019-2023 by Sukchan Lee <acetcom@gmail.com>
 *
 * This file is part of Open5GS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ogs-config.h"

int ogs_yaml_load_file(const char *path, yaml_document_t **new_document)
{
    FILE *file;
    yaml_parser_t parser;
    yaml_document_t *document = NULL;
    yaml_node_t *root;

    ogs_assert(path);
    ogs_assert(new_document);

    file = fopen(path, "rb");
    if (!file) {
        ogs_fatal("cannot open file `%s`", path);
        return OGS_ERROR;
    }

    if (!yaml_parser_initialize(&parser)) {
        ogs_error("yaml_parser_initialize() failed for '%s'", path);
        ogs_assert(!fclose(file));
        return OGS_ERROR;
    }
    yaml_parser_set_input_file(&parser, file);

    document = calloc(1, sizeof(yaml_document_t));
    if (!document) {
        ogs_error("calloc() failed for '%s'", path);
        yaml_parser_delete(&parser);
        ogs_assert(!fclose(file));
        return OGS_ERROR;
    }

    if (!yaml_parser_load(&parser, document)) {
        ogs_fatal("Failed to parse configuration file '%s'", path);
        switch (parser.error) {
        case YAML_MEMORY_ERROR:
            ogs_error("Memory error: Not enough memory for parsing");
            break;
        case YAML_READER_ERROR:
            if (parser.problem_value != -1)
                ogs_error("Reader error - %s: #%X at %zd", parser.problem,
                    parser.problem_value, parser.problem_offset);
            else
                ogs_error("Reader error - %s at %zd", parser.problem,
                    parser.problem_offset);
            break;
        case YAML_SCANNER_ERROR:
            if (parser.context)
                ogs_error("Scanner error - %s at line %zu, column %zu "
                        "%s at line %zu, column %zu", parser.context,
                        parser.context_mark.line+1,
                        parser.context_mark.column+1,
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            else
                ogs_error("Scanner error - %s at line %zu, column %zu",
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            break;
        case YAML_PARSER_ERROR:
            if (parser.context)
                ogs_error("Parser error - %s at line %zu, column %zu "
                        "%s at line %zu, column %zu", parser.context,
                        parser.context_mark.line+1,
                        parser.context_mark.column+1,
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            else
                ogs_error("Parser error - %s at line %zu, column %zu",
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            break;
        case YAML_COMPOSER_ERROR:
            /* An alias without its anchor, or an anchor defined twice */
            if (parser.context)
                ogs_error("Composer error - %s at line %zu, column %zu "
                        "%s at line %zu, column %zu", parser.context,
                        parser.context_mark.line+1,
                        parser.context_mark.column+1,
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            else
                ogs_error("Composer error - %s at line %zu, column %zu",
                        parser.problem, parser.problem_mark.line+1,
                        parser.problem_mark.column+1);
            break;
        default:
            /* The content of a file must not abort the daemon */
            ogs_error("Unknown YAML error [%d]", parser.error);
            break;
        }

        free(document);
        yaml_parser_delete(&parser);
        ogs_assert(!fclose(file));
        return OGS_ERROR;
    }

    yaml_parser_delete(&parser);
    ogs_assert(!fclose(file));

    /* All daemons start by looking up named top-level sections. */
    root = yaml_document_get_root_node(document);
    if (!root || root->type != YAML_MAPPING_NODE) {
        ogs_error("Expected a mapping at the root of '%s'", path);
        yaml_document_delete(document);
        free(document);
        return OGS_ERROR;
    }

    *new_document = document;
    return OGS_OK;
}

void ogs_yaml_free_file(yaml_document_t *document)
{
    ogs_assert(document);

    yaml_document_delete(document);
    free(document);
}

void ogs_yaml_iter_init(ogs_yaml_iter_t *iter, yaml_document_t *document)
{
    ogs_assert(iter);
    ogs_assert(document);

    memset(iter, 0, sizeof(ogs_yaml_iter_t));

    iter->document = document;
    iter->node = yaml_document_get_root_node(document);

    ogs_assert(iter->node);
    if (iter->node->type == YAML_MAPPING_NODE)
        iter->pair = iter->node->data.mapping.pairs.start - 1;
    else if (iter->node->type == YAML_SEQUENCE_NODE)
        iter->item = iter->node->data.sequence.items.start - 1;
}

void ogs_yaml_iter_init_file(ogs_yaml_iter_t *iter,
        yaml_document_t *document, const char *file)
{
    ogs_assert(file);

    ogs_yaml_iter_init(iter, document);
    iter->file = file;
}

int ogs_yaml_iter_next(ogs_yaml_iter_t *iter)
{
    ogs_assert(iter);
    ogs_assert(iter->document);
    ogs_assert(iter->node);

    if (iter->node->type == YAML_MAPPING_NODE)
    {
        if (iter->pair)
        {
            iter->pair++;
            if (iter->pair < iter->node->data.mapping.pairs.top)
                return 1;
        }

    }
    else if (iter->node->type == YAML_SEQUENCE_NODE)
    {
        if (iter->item)
        {
            iter->item++;
            if (iter->item < iter->node->data.sequence.items.top)
                return 1;
        }
    }

    return 0;
}

void ogs_yaml_iter_recurse(ogs_yaml_iter_t *parent, ogs_yaml_iter_t *iter)
{
    ogs_assert(parent);
    ogs_assert(parent->document);
    ogs_assert(parent->node);
    ogs_assert(iter);

    memset(iter, 0, sizeof(ogs_yaml_iter_t));

    iter->document = parent->document;
    iter->file = parent->file;

    if (parent->node->type == YAML_MAPPING_NODE)
    {
        ogs_assert(parent->pair);
        iter->node = yaml_document_get_node(
                parent->document, parent->pair->value);
        ogs_assert(iter->node);
        if (iter->node->type == YAML_MAPPING_NODE)
            iter->pair = iter->node->data.mapping.pairs.start - 1;
        else if (iter->node->type == YAML_SEQUENCE_NODE)
            iter->item = iter->node->data.sequence.items.start - 1;
    }
    else if (parent->node->type == YAML_SEQUENCE_NODE)
    {
        ogs_assert(parent->item);
        iter->node = yaml_document_get_node(parent->document, *parent->item);
        ogs_assert(iter->node);
        if (iter->node->type == YAML_MAPPING_NODE)
            iter->pair = iter->node->data.mapping.pairs.start - 1;
        else if (iter->node->type == YAML_SEQUENCE_NODE)
            iter->item = iter->node->data.sequence.items.start - 1;
    }
    else
        ogs_assert_if_reached();
}

int ogs_yaml_iter_type(ogs_yaml_iter_t *iter)
{
    ogs_assert(iter);
    ogs_assert(iter->node);

    return iter->node->type;
}

static const char *type_name(yaml_node_type_t type)
{
    switch (type) {
    case YAML_SCALAR_NODE: return "scalar";
    case YAML_MAPPING_NODE: return "mapping";
    case YAML_SEQUENCE_NODE: return "sequence";
    default: return "unknown";
    }
}

/* Only an iterator for a file other than the main configuration has a name */
static const char *iter_file(const ogs_yaml_iter_t *iter)
{
    if (iter->file)
        return iter->file;

    return ogs_config()->file ? ogs_config()->file : "configuration";
}

/* Report the location without exposing configuration values. The caller
 * identifies the option in its own log domain. libyaml counts from zero. */
#define YAML_LOCATION(iter, node) \
    iter_file(iter), \
    (node)->start_mark.line + 1, (node)->start_mark.column + 1

int ogs_yaml_iter_require_type(ogs_yaml_iter_t *iter,
        const char *key, yaml_node_type_t type)
{
    if (iter->node->type != type) {
        ogs_error("%s:%zu:%zu: Invalid %s: expected %s, got %s",
                YAML_LOCATION(iter, iter->node), key,
                type_name(type), type_name(iter->node->type));
        return OGS_ERROR;
    }
    return OGS_OK;
}

const char *ogs_yaml_iter_key(ogs_yaml_iter_t *iter)
{
    yaml_node_t *node;

    if (iter->node->type != YAML_MAPPING_NODE) {
        ogs_error("%s:%zu:%zu: Expected mapping, got %s",
                YAML_LOCATION(iter, iter->node), type_name(iter->node->type));
        return NULL;
    }

    ogs_assert(iter->pair);
    node = yaml_document_get_node(iter->document, iter->pair->key);
    ogs_assert(node);
    if (node->type != YAML_SCALAR_NODE) {
        ogs_error("%s:%zu:%zu: Invalid mapping key: expected scalar, got %s",
                YAML_LOCATION(iter, node), type_name(node->type));
        return NULL;
    }

    return (const char *)node->data.scalar.value;
}

static yaml_node_t *value_node(ogs_yaml_iter_t *iter)
{
    yaml_node_t *node;

    if (iter->node->type == YAML_SCALAR_NODE)
        return iter->node;

    if (iter->node->type == YAML_MAPPING_NODE) {
        ogs_assert(iter->pair);
        node = yaml_document_get_node(iter->document, iter->pair->value);
    } else {
        ogs_assert(iter->node->type == YAML_SEQUENCE_NODE);
        ogs_assert(iter->item);
        node = yaml_document_get_node(iter->document, *iter->item);
    }
    ogs_assert(node);
    return node;
}

const char *ogs_yaml_iter_value(ogs_yaml_iter_t *iter)
{
    yaml_node_t *node = value_node(iter);

    if (node->type != YAML_SCALAR_NODE) {
        const char *key = iter->node->type == YAML_MAPPING_NODE ?
            ogs_yaml_iter_key(iter) : NULL;

        ogs_error("%s:%zu:%zu: Invalid %s: expected scalar, got %s",
                YAML_LOCATION(iter, node), key ? key : "value",
                type_name(node->type));
        return NULL;
    }

    return (const char *)node->data.scalar.value;
}

int ogs_yaml_iter_has_value(ogs_yaml_iter_t *iter)
{
    /* Some options accept both a scalar and a mapping. Probing is silent. */
    return value_node(iter)->type == YAML_SCALAR_NODE;
}

int ogs_yaml_iter_recurse_values(ogs_yaml_iter_t *parent, ogs_yaml_iter_t *iter)
{
    ogs_yaml_iter_t item;
    const char *key;

    ogs_yaml_iter_recurse(parent, iter);
    if (iter->node->type == YAML_SCALAR_NODE)
        return OGS_OK;

    key = parent->node->type == YAML_MAPPING_NODE ?
        ogs_yaml_iter_key(parent) : NULL;
    if (iter->node->type != YAML_SEQUENCE_NODE) {
        ogs_error("%s:%zu:%zu: Invalid %s: expected scalar or sequence, got %s",
                YAML_LOCATION(iter, iter->node), key ? key : "value",
                type_name(iter->node->type));
        return OGS_ERROR;
    }

    /* Check every item before the caller starts applying the list.
     * Walk a copy so the caller still sees the first item. */
    item = *iter;
    while (ogs_yaml_iter_next(&item)) {
        yaml_node_t *node = value_node(&item);
        if (node->type != YAML_SCALAR_NODE) {
            ogs_error("%s:%zu:%zu: Invalid %s: expected scalar, got %s",
                    YAML_LOCATION(iter, node), key ? key : "sequence item",
                    type_name(node->type));
            return OGS_ERROR;
        }
    }
    return OGS_OK;
}

int ogs_yaml_iter_bool(ogs_yaml_iter_t *iter)
{
    yaml_node_t *node = value_node(iter);
    const char *value;

    if (node->type != YAML_SCALAR_NODE) {
        const char *key = iter->node->type == YAML_MAPPING_NODE ?
            ogs_yaml_iter_key(iter) : NULL;

        ogs_error("%s:%zu:%zu: Invalid %s: expected scalar, got %s",
                YAML_LOCATION(iter, node), key ? key : "boolean",
                type_name(node->type));
        return OGS_ERROR;
    }

    value = (const char *)node->data.scalar.value;
    if (!strcasecmp(value, "true") || !strcasecmp(value, "yes"))
        return 1;

    return atoi(value) != 0;
}
