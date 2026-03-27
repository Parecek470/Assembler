/**
 * utils.c implementation of helper functions for string manipulation.
 */
#include <string.h>
#include <ctype.h>
#include "utils.h"

void remove_comments(char *line)
{
    int inside_quote = 0;
    char *ptr = line;

    while (*ptr != '\0')
    {

        if (*ptr == '"')
        {
            inside_quote = !inside_quote;
        }

        if (*ptr == ';' && !inside_quote)
        {
            *ptr = '\0';
            return;
        }

        ptr++;
    }
}

void trim_line(char *line)
{
    char *start = line;
    char *end;
    size_t len;

    /* Trim leading whitespace */
    while (isspace((unsigned char)*start))
    {
        start++;
    }

    if (*start == '\0')
    {
        *line = '\0';
        return;
    }

    /* Move trimmed content to the beginning */
    if (start != line)
    {
        len = strlen(start);
        memmove(line, start, len + 1);
    }

    /* Trim trailing whitespace */
    end = line + strlen(line) - 1;
    while (end > line && isspace((unsigned char)*end))
    {
        end--;
    }
    *(end + 1) = '\0';
}