/* Prints what the program knows about its themes, for build.py: the web page then says
 * the same as the ? key. */
#include <stdio.h>

#include "../src/help.h"
#include "../src/themes.h"
#include "../src/version.h"

static void text(const char *key, const char *s, const char *end)
{
    printf("\"%s\": ", key);
    if (!s)
        printf("null");
    else {
        putchar('"');
        for (; *s; s++) {
            if (*s == '"' || *s == '\\')
                putchar('\\');
            putchar(*s);
        }
        putchar('"');
    }
    printf("%s", end);
}

int main(void)
{
    printf("{");
    text("version", VERSION, ",\n\"themes\": [\n");
    for (int i = 0; i < nthemes; i++) {
        const Help *help = help_for(themes[i].name);
        if (!help)
            return 1;
        printf("{");
        text("name", themes[i].name, ", ");
        text("desc", themes[i].desc, ", ");
        for (int r = 0; r < HELP_ROWS; r++)
            text(help_label[r], help->row[r], ", ");
        text("note", help->note, ", ");
        text("ascii", help->ascii, ", ");
        text("unicode", help->unicode, i + 1 < nthemes ? "},\n" : "}\n");
    }
    printf("]}\n");
    return 0;
}
