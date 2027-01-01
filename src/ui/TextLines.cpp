#include "ui/TextLines.h"

int LinesOf(std::string_view text, size_t length)
{
    int lines = 1;
    size_t start = 0;
    size_t space = 0;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '\n')
        {
            ++lines;
            start = i + 1;
            continue;
        }
        if (text[i] == ' ')
        {
            space = i;
        }
        if (i - start >= length && space > start)
        {
            ++lines;
            start = space + 1;
        }
    }
    return lines;
}
