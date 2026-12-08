/*
** main.c (tests)
*/

#include <stdarg.h>
#include "test.h"

int           g_checks = 0;
int           g_failures = 0;

void          check_failed(const char *file, int line, const char *format, ...)
{
  va_list     args;

  g_failures++;
  printf("FAIL %s:%d: ", file, line);
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
  printf("\n");
}

/*
** Parses TEST_HEADER followed by body as a level named "test". The level
** must be freed with free_level, whatever the result.
*/
int           parse_text(t_level *level, const char *body)
{
  char        *text;
  int         ret;

  if (SDL_asprintf(&text, "%s%s", TEST_HEADER, body) < 0)
    return (-1);
  ret = parse_level(level, "test", text);
  SDL_free(text);
  return (ret);
}

/*
** Runs every suite. The parser's error messages, expected by the tests,
** go to stderr; the failures and the summary to stdout. Returns 1 if a
** check failed.
*/
int           main(void)
{
  static const struct
  {
    const char  *name;
    void        (*run)(void);
  } suites[] =
  {
    {"level", test_level},
    {"player", test_player},
    {"color", test_color},
    {"render", test_render},
    {"mechanism", test_mechanism},
    {"stats", test_stats},
    {"weapon", test_weapon}
  };
  int         failures;

  for (size_t i = 0; i < SDL_arraysize(suites); i++)
  {
    failures = g_failures;
    suites[i].run();
    printf("%-10s %s\n", suites[i].name,
           g_failures == failures ? "ok" : "FAILED");
  }
  printf("%d checks, %d failed\n", g_checks, g_failures);
  SDL_Quit();
  return (g_failures != 0);
}
