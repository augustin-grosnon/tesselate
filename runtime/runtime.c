#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    RuntimeErrorExitCode = 84,
    WordCapacity = 128
};

static _Noreturn void fail(
    const char* message
)
{
    fflush(stdout);
    fprintf(stderr, "Runtime error: %s\n", message);
    exit(RuntimeErrorExitCode);
}

void tsl_write_int(
    int64_t value
)
{
    printf("%" PRId64, value);
}

void tsl_write_float(
    double value
)
{
    char text[WordCapacity];
    snprintf(text, sizeof text, "%.6f", value);
    char* last = text + strlen(text) - 1;
    while (*last == '0')
    {
        --last;
    }
    if (*last == '.')
    {
        --last;
    }
    last[1] = '\0';
    fputs(strcmp(text, "-0") == 0 ? "0" : text, stdout);
}

void tsl_write_text(
    const char* text
)
{
    fputs(text, stdout);
}

void tsl_write_newline(void)
{
    putchar('\n');
}

static void readWord(
    char* word
)
{
    int next = getchar();
    while (next != EOF && isspace(next))
    {
        next = getchar();
    }
    size_t length = 0;
    while (next != EOF && !isspace(next))
    {
        if (length + 1 == WordCapacity)
        {
            fail("invalid input");
        }
        word[length++] = (char)next;
        next = getchar();
    }
    if (length == 0)
    {
        fail("invalid input");
    }
    word[length] = '\0';
}

int64_t tsl_read_int(void)
{
    char word[WordCapacity];
    readWord(word);
    char* end = NULL;
    errno = 0;
    const long long value = strtoll(word, &end, 10);
    if (errno != 0 || *end != '\0' || !(isdigit((unsigned char)word[0]) || word[0] == '-' || word[0] == '+'))
    {
        fail("invalid input");
    }
    return value;
}

double tsl_read_float(void)
{
    char word[WordCapacity];
    readWord(word);
    char* end = NULL;
    errno = 0;
    const double value = strtod(word, &end);
    if (errno != 0 || *end != '\0' || !isfinite(value) || strpbrk(word, "xXnNiI") != NULL)
    {
        fail("invalid input");
    }
    return value;
}

void tsl_index_error(void)
{
    fail("index out of bounds");
}

void tsl_division_error(void)
{
    fail("division by zero");
}
