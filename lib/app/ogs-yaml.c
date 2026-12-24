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

#include "ogs-app.h"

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

/* The subscriber and policy files are parsed with the same iterators as the
 * main configuration file. Name the file that the document came from. */
static const char *document_file(yaml_document_t *document)
{
    if (document == ogs_app()->subscriber_document)
        return ogs_app()->subscriber_file;
    if (document == ogs_app()->policy_document)
        return ogs_app()->policy_file;

    return ogs_app()->file ? ogs_app()->file : "configuration";
}

/* Report the location without exposing configuration values. The caller
 * identifies the option in its own log domain. libyaml counts from zero. */
#define YAML_LOCATION(iter, node) \
    document_file((iter)->document), \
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
