##
## C/SDL3 Raycaster Makefile
##

SRC		=	./src/main.c	\
			./src/color.c	\
			./src/texture.c	\
			./src/fps.c		\
			./src/minimap.c	\
			./src/player.c	\
			./src/level.c	\
			./src/render.c	\
			./src/sprite.c	\
			./src/mechanism.c	\
			./src/stats.c	\
			./src/hud.c		\
			./src/dda.c		\
			./src/weapon.c	\
			./src/crt.c

TEST_SRC	=	./tests/main.c			\
				./tests/test_level.c	\
				./tests/test_player.c	\
				./tests/test_color.c	\
				./tests/test_render.c	\
				./tests/test_mechanism.c	\
				./tests/test_stats.c	\
				./tests/test_weapon.c

## The binaries stay in the repository root: the level and the images are
## loaded relative to the executable's directory.
NAME		=	raycaster
DEBUG_NAME	=	raycaster_debug
TEST_NAME	=	raycaster_tests

CC		=	gcc

RM		=	rm -f

## Each build keeps its objects (and their .d dependency files) apart
BUILD	=	./build
REL_OBJ	=	$(SRC:./%.c=$(BUILD)/release/%.o)
DBG_OBJ	=	$(SRC:./%.c=$(BUILD)/debug/%.o)
TST_OBJ	=	$(filter-out $(BUILD)/test/src/main.o,$(SRC:./%.c=$(BUILD)/test/%.o)) \
			$(TEST_SRC:./%.c=$(BUILD)/test/%.o)

CFLAGS	=	-W -Wall -Wextra -Werror -MMD -MP
CFLAGS	+=	-I./hds/

REL_FLAGS	=	-O2
ASAN_FLAGS	=	-g -O1 -fsanitize=address -fno-omit-frame-pointer

LDLIBS	=	-lSDL3 -lm

all		:	$(NAME)

$(NAME)	:	$(REL_OBJ)
			$(CC) -o $@ $^ $(LDLIBS)

$(DEBUG_NAME)	:	$(DBG_OBJ)
					$(CC) -fsanitize=address -o $@ $^ $(LDLIBS)

$(TEST_NAME)	:	$(TST_OBJ)
					$(CC) -fsanitize=address -o $@ $^ $(LDLIBS)

$(BUILD)/release/%.o	:	%.c
							@mkdir -p $(@D)
							$(CC) $(CFLAGS) $(REL_FLAGS) -c -o $@ $<

$(BUILD)/debug/%.o	:	%.c
						@mkdir -p $(@D)
						$(CC) $(CFLAGS) $(ASAN_FLAGS) -c -o $@ $<

$(BUILD)/test/%.o	:	%.c
						@mkdir -p $(@D)
						$(CC) $(CFLAGS) $(ASAN_FLAGS) -I./tests/ -c -o $@ $<

debug	:	$(DEBUG_NAME)

test	:	$(TEST_NAME)
			./$(TEST_NAME)

clean	:
			$(RM) -r $(BUILD)

fclean	:	clean
			$(RM) $(NAME) $(DEBUG_NAME) $(TEST_NAME)

re		:	fclean
			$(MAKE) all

-include $(REL_OBJ:.o=.d) $(DBG_OBJ:.o=.d) $(TST_OBJ:.o=.d)

.PHONY	:	all debug test clean fclean re
