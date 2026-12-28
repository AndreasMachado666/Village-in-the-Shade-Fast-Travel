#ifndef FAST_TRAVEL_LOCALIZATION_H
#define FAST_TRAVEL_LOCALIZATION_H

#include <stddef.h>
#include "localization_en.generated.h"

/* English is currently the only populated catalog. A future verified locale
 * can supply a partial table; absent entries fall back to English.
 * The native-language safety gate is deliberately separate.
 */
static const char *ft_text_from(const char *const *catalog, FtTextId id)
{
    if ((unsigned)id >= FT_TEXT_COUNT)
        return "";
    if (catalog && catalog[id] && catalog[id][0])
        return catalog[id];
    return ft_english_text[id];
}

static const char *ft_text(FtTextId id)
{
    return ft_text_from(ft_english_text, id);
}

static size_t ft_text_length(const char *text)
{
    size_t length = 0;
    while (text[length])
        ++length;
    return length;
}

/* Insert the dog name at the translator-selected position. Output is bounded
 * and NUL-terminated on success; on failure the destination is empty.
 * The caller remains responsible for validating user-controlled markup.
 */
static int ft_format_dog_from(char *out, size_t capacity,
                              const char *pattern, const char *dog)
{
    static const char placeholder[] = "{dog}";
    size_t used = 0;
    unsigned substitutions = 0;

    if (!out || !capacity)
        return 0;
    out[0] = 0;
    if (!pattern || !dog)
        return 0;

    while (*pattern) {
        size_t matched = 0;
        while (placeholder[matched] && pattern[matched] &&
               placeholder[matched] == pattern[matched])
            ++matched;
        if (!placeholder[matched]) {
            if (++substitutions != 1)
                goto fail;
            for (const char *p = dog; *p; ++p) {
                if (used == capacity - 1)
                    goto fail;
                out[used++] = *p;
            }
            pattern += matched;
        } else {
            if (used == capacity - 1)
                goto fail;
            out[used++] = *pattern++;
        }
    }
    if (substitutions != 1)
        goto fail;
    out[used] = 0;
    return 1;

fail:
    out[0] = 0;
    return 0;
}

static int ft_format_dog(char *out, size_t capacity, FtTextId id, const char *dog)
{
    return ft_format_dog_from(out, capacity, ft_text(id), dog);
}

#endif
