/*
** test.h
*/

#ifndef TEST_H_
#define TEST_H_

#include "raycaster.h"

// Counters of the checks run and failed, defined in tests/main.c
extern int  g_checks;
extern int  g_failures;

void      check_failed(const char *file, int line, const char *format, ...);

// Each check counts; a failure prints where, what and the values, and the
// suite goes on, so one run reports every failure.
#define CHECK(cond)                                                       \
  do {                                                                    \
    g_checks++;                                                           \
    if (!(cond))                                                          \
      check_failed(__FILE__, __LINE__, "%s", #cond);                      \
  } while (0)

#define CHECK_INT(a, b)                                                   \
  do {                                                                    \
    long long check_a_ = (long long)(a);                                  \
    long long check_b_ = (long long)(b);                                  \
    g_checks++;                                                           \
    if (check_a_ != check_b_)                                             \
      check_failed(__FILE__, __LINE__, "%s == %s (%lld != %lld)",         \
                   #a, #b, check_a_, check_b_);                           \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                             \
  do {                                                                    \
    double check_a_ = (a);                                                \
    double check_b_ = (b);                                                \
    g_checks++;                                                           \
    if (!(fabs(check_a_ - check_b_) <= (eps)))                            \
      check_failed(__FILE__, __LINE__, "%s ~= %s (%g != %g)",             \
                   #a, #b, check_a_, check_b_);                           \
  } while (0)

// Header of the levels built by parse_text: a texture, a floor '.', a wall
// '1', a solid sprite 'P' (pillar), a non solid one 'p' (plant) and a door
// 'D'. It is
// TEST_HEADER_LINES lines long, for the line numbers of errors.
#define TEST_HEADER                                                       \
  "texture t assets/textures/wood.png\n"                                             \
  "floor . t t\n"                                                         \
  "wall 1 t\n"                                                            \
  "sprite pillar assets/sprites/pillar.png solid\n"                         \
  "sprite plant assets/sprites/plant.png\n"                                 \
  "prop P . pillar\n"                                                     \
  "prop p . plant\n"                                                      \
  "door D . t\n"
#define TEST_HEADER_LINES 8

int       parse_text(t_level *level, const char *body);

// Suites
void      test_level(void);
void      test_player(void);
void      test_color(void);
void      test_render(void);
void      test_mechanism(void);
void      test_stats(void);
void      test_weapon(void);

#endif /* !TEST_H_ */
