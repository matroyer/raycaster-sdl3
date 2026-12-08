/*
** level.c
*/

#include <stdarg.h>
#include "raycaster.h"

/*
** Level files are text, one directive per line. Empty lines and lines
** starting with # are skipped, words are separated by spaces or tabs:
**
**   texture <name> <png>            a TEX_W x TEX_H image, relative to the
**                                   executable, used by the tiles below
**   floor <char> <floor> <ceiling>  a tile to walk on, with the textures of
**                                   its floor and its ceiling
**   wall <char> <texture>           a solid tile, the same on every face
**   wall <char> <n> <e> <s> <w>     a solid tile, one texture per face
**   sprite <name> <png> [solid] [icon <png>]
**                                   a TEX_W x TEX_H image with transparency,
**                                   drawn standing in a cell; a solid one
**                                   blocks the way. The icon, MINIMAP_ICON
**                                   square, shows its cells on the maps
**                                   (without one, they show as floor).
**   prop <char> <tile> <sprite>     a floor tile (defined above) with that
**                                   sprite at the center of the cell
**   item <char> <tile> <sprite> <kind> [amount]
**                                   a floor tile with a sprite that the
**                                   player picks up by walking onto it
**                                   (the sprite must not be solid). The
**                                   kind is health (amount 25 by default),
**                                   ammo (8), treasure (100: the score),
**                                   gold_key or silver_key (no amount)
**   door <char> <tile> <texture> [gold|silver]
**                                   a door on a floor tile without sprite:
**                                   a panel with that texture across the
**                                   middle of the cell, that slides aside.
**                                   It must stand between two walls, on
**                                   opposite sides. With a color, it opens
**                                   only for a player holding that key.
**   lever <char> <off> <on>         a wall whose faces all show the
**                                   texture off, or on once used; using
**                                   it toggles its targets
**   plate <char> <tile>             a floor tile that toggles its targets
**                                   each time the player enters it
**   secret <char> <wall> <floor>    a wall tile that opens for good into
**                                   the floor tile (without sprite) when
**                                   a target
**   teleport <char> <tile>          a floor tile that sends the player to
**                                   its destination
**   stairs <char> <tile> <level> <x> <y> <n|e|s|w>
**                                   a floor tile that leads to the cell
**                                   (x, y) of another level file (relative
**                                   to the executable), facing that way;
**                                   checked only when taken
**   link <x> <y> <x> <y>            from the lever or the plate in the
**                                   first cell to a door or a secret wall
**                                   in the second (a linked door only
**                                   moves through its levers and plates),
**                                   or from a teleporter to its destination,
**                                   a floor (one each)
**   start <x> <y> <n|e|s|w>         the player's cell and facing
**   map                             the grid, on every line that follows
**
** Each grid line is a row of the map (map x, going south) and each
** character a cell (map y, going east), so the file reads like the minimap.
** Every row has the same length and every character must be a tile.
** The grid does not need a solid border: rays and the player stop at its
** edge.
** Tiles made from another tile (prop, item, door, plate, secret, teleport,
** stairs) take
** a copy of it, which cannot be a mechanism; a plate or a teleporter may
** hold a sprite that is not solid.
*/

#define NB_TILE_CHARS   128
#define MAX_WORDS       8

// A link directive, kept until the grid is read
typedef struct      s_link
{
  int             from_x;
  int             from_y;
  int             to_x;
  int             to_y;
  int             line;
} t_link;

typedef struct      s_parser
{
  t_level         *level;
  const char      *name;
  int             line;
  char            *texture_names[MAX_TEXTURES];
  char            *sprite_names[MAX_SPRITES];
  t_cell          tiles[NB_TILE_CHARS];
  bool            defined[NB_TILE_CHARS];
  bool            is_mech[NB_TILE_CHARS];
  t_mech          tile_mechs[NB_TILE_CHARS];
  t_link          links[MAX_LEVEL_LINKS];
  int             nb_links;
  bool            has_start;
  int             map_line;
} t_parser;

static int    parse_error(t_parser *p, const char *format, ...)
{
  va_list     args;

  fprintf(stderr, "%s:%d: ", p->name, p->line);
  va_start(args, format);
  vfprintf(stderr, format, args);
  va_end(args);
  fprintf(stderr, "\n");
  return (-1);
}

/*
** Index of the texture called name, or -1 after printing an error.
*/
static int    find_texture(t_parser *p, const char *name)
{
  for (int i = 0; i < p->level->nb_textures; i++)
    if (SDL_strcmp(p->texture_names[i], name) == 0)
      return (i);
  parse_error(p, "unknown texture '%s'", name);
  return (-1);
}

static int    parse_texture(t_parser *p, char **words, int nb_words)
{
  t_level     *level;

  level = p->level;
  if (nb_words != 3)
    return (parse_error(p, "usage: texture <name> <png>"));
  for (int i = 0; i < level->nb_textures; i++)
    if (SDL_strcmp(p->texture_names[i], words[1]) == 0)
      return (parse_error(p, "texture '%s' is already defined", words[1]));
  if (level->nb_textures == MAX_TEXTURES)
    return (parse_error(p, "more than %d textures", MAX_TEXTURES));
  p->texture_names[level->nb_textures] = SDL_strdup(words[1]);
  level->texture_files[level->nb_textures] = SDL_strdup(words[2]);
  level->nb_textures++;
  if (!p->texture_names[level->nb_textures - 1]
      || !level->texture_files[level->nb_textures - 1])
    return (parse_error(p, "out of memory"));
  return (0);
}

/*
** Checks that word is a single printable character not used by another
** tile, and returns it, or -1.
*/
static int    tile_char(t_parser *p, const char *word)
{
  int         c;

  c = (unsigned char)word[0];
  if (word[1] != '\0' || c <= ' ' || c >= NB_TILE_CHARS - 1)
    return (parse_error(p, "a tile must be one printable character, not '%s'",
                        word));
  if (p->defined[c])
    return (parse_error(p, "tile '%c' is already defined", c));
  return (c);
}

static int    parse_floor(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;

  if (nb_words != 4)
    return (parse_error(p, "usage: floor <char> <floor> <ceiling>"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  cell.type = CELL_FLOOR;
  for (int f = 0; f < NB_FACES; f++)
    cell.wall_tex[f] = -1;
  cell.floor_tex = find_texture(p, words[2]);
  cell.ceiling_tex = find_texture(p, words[3]);
  cell.sprite = -1;
  cell.door = -1;
  cell.mech = -1;
  cell.item = PICKUP_NONE;
  cell.amount = 0;
  cell.explored = false;
  if (cell.floor_tex < 0 || cell.ceiling_tex < 0)
    return (-1);
  p->tiles[c] = cell;
  p->defined[c] = true;
  return (0);
}

static int    parse_wall(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;

  if (nb_words != 3 && nb_words != 2 + NB_FACES)
    return (parse_error(p, "usage: wall <char> <texture> "
                        "or wall <char> <n> <e> <s> <w>"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  cell.type = CELL_WALL;
  for (int f = 0; f < NB_FACES; f++)
  {
    cell.wall_tex[f] = find_texture(p, words[nb_words == 3 ? 2 : 2 + f]);
    if (cell.wall_tex[f] < 0)
      return (-1);
  }
  cell.floor_tex = -1;
  cell.ceiling_tex = -1;
  cell.sprite = -1;
  cell.door = -1;
  cell.mech = -1;
  cell.item = PICKUP_NONE;
  cell.amount = 0;
  cell.explored = false;
  p->tiles[c] = cell;
  p->defined[c] = true;
  return (0);
}

static int    parse_sprite(t_parser *p, char **words, int nb_words)
{
  t_level     *level;
  bool        solid;
  int         i;

  level = p->level;
  solid = (nb_words > 3 && SDL_strcmp(words[3], "solid") == 0);
  if (nb_words != 3 + solid
      && (nb_words != 5 + solid || SDL_strcmp(words[3 + solid], "icon") != 0))
    return (parse_error(p, "usage: sprite <name> <png> [solid] [icon <png>]"));
  for (i = 0; i < level->nb_sprites; i++)
    if (SDL_strcmp(p->sprite_names[i], words[1]) == 0)
      return (parse_error(p, "sprite '%s' is already defined", words[1]));
  if (level->nb_sprites == MAX_SPRITES)
    return (parse_error(p, "more than %d sprites", MAX_SPRITES));
  i = level->nb_sprites++;
  p->sprite_names[i] = SDL_strdup(words[1]);
  level->sprite_files[i] = SDL_strdup(words[2]);
  level->sprite_solid[i] = solid;
  if (nb_words == 5 + solid)
  {
    level->sprite_icons[i] = SDL_strdup(words[4 + solid]);
    if (!level->sprite_icons[i])
      return (parse_error(p, "out of memory"));
  }
  if (!p->sprite_names[i] || !level->sprite_files[i])
    return (parse_error(p, "out of memory"));
  return (0);
}

/*
** Base tile of a derived tile, which must be of the given type and not a
** mechanism, or -1 after printing an error.
*/
static int    base_tile(t_parser *p, const char *word, int type)
{
  int         base;

  base = (unsigned char)word[0];
  if (word[1] != '\0' || base >= NB_TILE_CHARS || !p->defined[base])
    return (parse_error(p, "unknown tile '%s'", word));
  if (p->tiles[base].type != type)
    return (parse_error(p, "tile '%c' is not a %s", base,
                        type == CELL_FLOOR ? "floor" : "wall"));
  if (p->is_mech[base])
    return (parse_error(p, "tile '%c' is a mechanism", base));
  if (p->tiles[base].item != PICKUP_NONE)
    return (parse_error(p, "tile '%c' is a pickup", base));
  return (base);
}

static int    floor_tile(t_parser *p, const char *word)
{
  return (base_tile(p, word, CELL_FLOOR));
}

/*
** A tile made of an existing floor tile with a sprite in its center.
*/
static int    parse_prop(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;
  int         base;

  if (nb_words != 4)
    return (parse_error(p, "usage: prop <char> <tile> <sprite>"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  base = floor_tile(p, words[2]);
  if (base < 0)
    return (-1);
  cell = p->tiles[base];
  cell.sprite = -1;
  for (int i = 0; i < p->level->nb_sprites; i++)
    if (SDL_strcmp(p->sprite_names[i], words[3]) == 0)
      cell.sprite = i;
  if (cell.sprite < 0)
    return (parse_error(p, "unknown sprite '%s'", words[3]));
  p->tiles[c] = cell;
  p->defined[c] = true;
  return (0);
}

/*
** Parses a non-negative integer that is the whole word, or returns -1.
*/
static int    parse_count(const char *word)
{
  char        *end;
  long        value;

  value = SDL_strtol(word, &end, 10);
  if (end == word || *end != '\0' || value < 0 || value > SDL_MAX_SINT32)
    return (-1);
  return ((int)value);
}

/*
** The pickup kinds an item directive names, and the amount each is worth
** unless the directive gives one (keys have none).
*/
static const struct
{
  const char  *name;
  int         kind;
  int         amount;
} g_pickups[] =
{
  {"health", PICKUP_HEALTH, 25},
  {"ammo", PICKUP_AMMO, 8},
  {"treasure", PICKUP_TREASURE, 100},
  {"gold_key", PICKUP_KEY_GOLD, 0},
  {"silver_key", PICKUP_KEY_SILVER, 0}
};

/*
** A tile made of an existing floor tile with a pickup sprite in its center.
*/
static int    parse_item(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;
  int         base;
  size_t      k;
  int         amount;

  if (nb_words != 5 && nb_words != 6)
    return (parse_error(p, "usage: item <char> <tile> <sprite> <kind> [amount]"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  base = floor_tile(p, words[2]);
  if (base < 0)
    return (-1);
  cell = p->tiles[base];
  cell.sprite = -1;
  for (int i = 0; i < p->level->nb_sprites; i++)
    if (SDL_strcmp(p->sprite_names[i], words[3]) == 0)
      cell.sprite = i;
  if (cell.sprite < 0)
    return (parse_error(p, "unknown sprite '%s'", words[3]));
  if (p->level->sprite_solid[cell.sprite])
    return (parse_error(p, "a pickup cannot use the solid sprite '%s'", words[3]));
  for (k = 0; k < SDL_arraysize(g_pickups); k++)
    if (SDL_strcmp(g_pickups[k].name, words[4]) == 0)
      break;
  if (k == SDL_arraysize(g_pickups))
    return (parse_error(p, "unknown pickup '%s'", words[4]));
  amount = g_pickups[k].amount;
  if (nb_words == 6 && amount == 0)
    return (parse_error(p, "a %s has no amount", words[4]));
  if (nb_words == 6)
    amount = parse_count(words[5]);
  if (amount <= 0 && nb_words == 6)
    return (parse_error(p, "the amount must be a positive number, not '%s'",
                        words[5]));
  cell.item = g_pickups[k].kind;
  cell.amount = amount;
  p->tiles[c] = cell;
  p->defined[c] = true;
  return (0);
}

/*
** A door: a floor tile without sprite, with a panel across the cell. The
** panel's texture is kept in wall_tex[0], and the key it needs in amount,
** until collect_doors makes the door.
*/
static int    parse_door(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;
  int         base;

  if (nb_words != 4 && nb_words != 5)
    return (parse_error(p, "usage: door <char> <tile> <texture> [gold|silver]"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  base = floor_tile(p, words[2]);
  if (base < 0)
    return (-1);
  cell = p->tiles[base];
  if (cell.sprite >= 0)
    return (parse_error(p, "a door cannot stand on a sprite"));
  cell.type = CELL_DOOR;
  cell.wall_tex[0] = find_texture(p, words[3]);
  if (cell.wall_tex[0] < 0)
    return (-1);
  cell.item = PICKUP_NONE;
  cell.amount = 0;
  if (nb_words == 5 && SDL_strcmp(words[4], "gold") == 0)
    cell.amount = KEY_GOLD;
  else if (nb_words == 5 && SDL_strcmp(words[4], "silver") == 0)
    cell.amount = KEY_SILVER;
  else if (nb_words == 5)
    return (parse_error(p, "a door's key is gold or silver, not '%s'", words[4]));
  p->tiles[c] = cell;
  p->defined[c] = true;
  return (0);
}

/*
** Defines tile c as cell, the mechanism mech.
*/
static int    define_mech(t_parser *p, int c, const t_cell *cell, int type)
{
  p->tiles[c] = *cell;
  p->defined[c] = true;
  p->is_mech[c] = true;
  SDL_zero(p->tile_mechs[c]);
  p->tile_mechs[c].type = type;
  return (0);
}

static int    parse_lever(t_parser *p, char **words, int nb_words)
{
  t_cell      cell;
  int         c;
  int         off;
  int         on;

  if (nb_words != 4)
    return (parse_error(p, "usage: lever <char> <off texture> <on texture>"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  off = find_texture(p, words[2]);
  on = find_texture(p, words[3]);
  if (off < 0 || on < 0)
    return (-1);
  cell.type = CELL_WALL;
  for (int f = 0; f < NB_FACES; f++)
    cell.wall_tex[f] = off;
  cell.floor_tex = -1;
  cell.ceiling_tex = -1;
  cell.sprite = -1;
  cell.door = -1;
  cell.mech = -1;
  cell.item = PICKUP_NONE;
  cell.amount = 0;
  cell.explored = false;
  define_mech(p, c, &cell, MECH_LEVER);
  p->tile_mechs[c].tex_off = off;
  p->tile_mechs[c].tex_on = on;
  return (0);
}

/*
** A plate or a teleporter: a floor tile, without a solid sprite.
*/
static int    parse_floor_mech(t_parser *p, char **words, int nb_words,
                               int type)
{
  int         c;
  int         base;

  if (nb_words != 3)
    return (parse_error(p, "usage: %s <char> <tile>", words[0]));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  base = floor_tile(p, words[2]);
  if (base < 0)
    return (-1);
  if (p->tiles[base].sprite >= 0
      && p->level->sprite_solid[p->tiles[base].sprite])
    return (parse_error(p, "a %s cannot hold a solid sprite", words[0]));
  return (define_mech(p, c, &p->tiles[base], type));
}

static int    parse_secret(t_parser *p, char **words, int nb_words)
{
  int         c;
  int         wall;
  int         floor;

  if (nb_words != 4)
    return (parse_error(p, "usage: secret <char> <wall tile> <floor tile>"));
  c = tile_char(p, words[1]);
  if (c < 0)
    return (-1);
  wall = base_tile(p, words[2], CELL_WALL);
  if (wall < 0)
    return (-1);
  floor = floor_tile(p, words[3]);
  if (floor < 0)
    return (-1);
  if (p->tiles[floor].sprite >= 0)
    return (parse_error(p, "a secret wall cannot open on a sprite"));
  define_mech(p, c, &p->tiles[wall], MECH_SECRET);
  p->tile_mechs[c].open_cell = p->tiles[floor];
  return (0);
}

/*
** The facing named by word (n, e, s or w), or -1.
*/
static int    parse_facing(const char *word)
{
  static const char *facings[4] =
  {
    [FACING_S] = "s", [FACING_E] = "e", [FACING_N] = "n", [FACING_W] = "w"
  };

  for (int f = 0; f < 4; f++)
    if (SDL_strcmp(word, facings[f]) == 0)
      return (f);
  return (-1);
}

static int    parse_start(t_parser *p, char **words, int nb_words)
{
  t_level     *level;

  level = p->level;
  if (nb_words != 4)
    return (parse_error(p, "usage: start <x> <y> <n|e|s|w>"));
  level->start_x = parse_count(words[1]);
  level->start_y = parse_count(words[2]);
  if (level->start_x < 0 || level->start_y < 0)
    return (parse_error(p, "the start cell must be two numbers from 0"));
  level->start_facing = parse_facing(words[3]);
  if (level->start_facing < 0)
    return (parse_error(p, "the start facing must be n, e, s or w"));
  p->has_start = true;
  return (0);
}

/*
** Stairs: a floor tile, without a solid sprite, leading to a cell of
** another level. The template keeps its own copy of the file name.
*/
static int    parse_stairs(t_parser *p, char **words, int nb_words)
{
  t_mech      *mech;
  int         c;

  if (nb_words != 7)
    return (parse_error(p, "usage: stairs <char> <tile> <level> <x> <y> "
                        "<n|e|s|w>"));
  if (parse_floor_mech(p, words, 3, MECH_STAIRS) != 0)
    return (-1);
  c = (unsigned char)words[1][0];
  mech = &p->tile_mechs[c];
  mech->dest_x = parse_count(words[4]);
  mech->dest_y = parse_count(words[5]);
  mech->dest_facing = parse_facing(words[6]);
  if (mech->dest_x < 0 || mech->dest_y < 0 || mech->dest_facing < 0)
    return (parse_error(p, "the stairs lead to two numbers from 0 and a "
                        "facing, n, e, s or w"));
  mech->level_file = SDL_strdup(words[3]);
  if (!mech->level_file)
    return (parse_error(p, "out of memory"));
  return (0);
}

/*
** Keeps a link until the grid is read, as it names cells.
*/
static int    parse_link(t_parser *p, char **words, int nb_words)
{
  t_link      *link;

  if (nb_words != 5)
    return (parse_error(p, "usage: link <x> <y> <x> <y>"));
  if (p->nb_links == MAX_LEVEL_LINKS)
    return (parse_error(p, "more than %d links", MAX_LEVEL_LINKS));
  link = &p->links[p->nb_links++];
  link->from_x = parse_count(words[1]);
  link->from_y = parse_count(words[2]);
  link->to_x = parse_count(words[3]);
  link->to_y = parse_count(words[4]);
  link->line = p->line;
  if (link->from_x < 0 || link->from_y < 0 || link->to_x < 0 || link->to_y < 0)
    return (parse_error(p, "a link takes four numbers from 0"));
  return (0);
}

/*
** Builds the cells from the grid lines rows[0..nb_rows - 1], whose line
** numbers start at first_line. The mech of a mechanism's cell holds its
** tile character until collect_mechs makes the mechanism.
*/
static int    parse_grid(t_parser *p, char **rows, int nb_rows, int first_line)
{
  t_level     *level;
  int         c;

  level = p->level;
  p->line = first_line;
  p->map_line = first_line;
  if (nb_rows == 0)
    return (parse_error(p, "the map is empty"));
  level->size_x = nb_rows;
  level->size_y = (int)SDL_strlen(rows[0]);
  level->cells = SDL_calloc((size_t)level->size_x * level->size_y, sizeof(t_cell));
  if (!level->cells)
    return (parse_error(p, "out of memory"));
  for (int x = 0; x < nb_rows; x++)
  {
    p->line = first_line + x;
    if ((int)SDL_strlen(rows[x]) != level->size_y)
      return (parse_error(p, "map rows must all be %d characters long",
                          level->size_y));
    for (int y = 0; y < level->size_y; y++)
    {
      c = (unsigned char)rows[x][y];
      if (c >= NB_TILE_CHARS || !p->defined[c])
        return (parse_error(p, "'%c' is not a tile", rows[x][y]));
      level->cells[x * level->size_y + y] = p->tiles[c];
      if (p->is_mech[c])
        level->cells[x * level->size_y + y].mech = c;
    }
  }
  return (0);
}

/*
** Splits line in place into at most MAX_WORDS words.
*/
static int    split_words(char *line, char **words)
{
  char        *save;
  char        *word;
  int         nb_words;

  nb_words = 0;
  word = SDL_strtok_r(line, " \t", &save);
  while (word && nb_words < MAX_WORDS)
  {
    words[nb_words++] = word;
    word = SDL_strtok_r(NULL, " \t", &save);
  }
  return (word ? MAX_WORDS + 1 : nb_words);
}

static int    parse_directive(t_parser *p, char **words, int nb_words)
{
  if (nb_words > MAX_WORDS)
    return (parse_error(p, "too many words"));
  if (SDL_strcmp(words[0], "texture") == 0)
    return (parse_texture(p, words, nb_words));
  if (SDL_strcmp(words[0], "floor") == 0)
    return (parse_floor(p, words, nb_words));
  if (SDL_strcmp(words[0], "wall") == 0)
    return (parse_wall(p, words, nb_words));
  if (SDL_strcmp(words[0], "sprite") == 0)
    return (parse_sprite(p, words, nb_words));
  if (SDL_strcmp(words[0], "prop") == 0)
    return (parse_prop(p, words, nb_words));
  if (SDL_strcmp(words[0], "item") == 0)
    return (parse_item(p, words, nb_words));
  if (SDL_strcmp(words[0], "door") == 0)
    return (parse_door(p, words, nb_words));
  if (SDL_strcmp(words[0], "lever") == 0)
    return (parse_lever(p, words, nb_words));
  if (SDL_strcmp(words[0], "plate") == 0)
    return (parse_floor_mech(p, words, nb_words, MECH_PLATE));
  if (SDL_strcmp(words[0], "secret") == 0)
    return (parse_secret(p, words, nb_words));
  if (SDL_strcmp(words[0], "teleport") == 0)
    return (parse_floor_mech(p, words, nb_words, MECH_TELEPORT));
  if (SDL_strcmp(words[0], "stairs") == 0)
    return (parse_stairs(p, words, nb_words));
  if (SDL_strcmp(words[0], "link") == 0)
    return (parse_link(p, words, nb_words));
  if (SDL_strcmp(words[0], "start") == 0)
    return (parse_start(p, words, nb_words));
  return (parse_error(p, "unknown directive '%s'", words[0]));
}

/*
** Cuts text into lines in place, without their \r\n, and returns them.
** Trailing empty lines are dropped.
*/
static char   **split_lines(char *text, int *nb_lines)
{
  char        **lines;
  char        *end;
  char        *next;
  size_t      len;
  int         n;

  n = 1;
  for (char *c = text; *c; c++)
    n += (*c == '\n');
  lines = SDL_malloc(n * sizeof(char *));
  if (!lines)
    return (NULL);
  n = 0;
  while (*text)
  {
    lines[n++] = text;
    end = SDL_strchr(text, '\n');
    next = end ? end + 1 : text + SDL_strlen(text);
    if (end)
      *end = '\0';
    len = SDL_strlen(text);
    if (len > 0 && text[len - 1] == '\r')
      text[len - 1] = '\0';
    text = next;
  }
  while (n > 0 && lines[n - 1][0] == '\0')
    n--;
  *nb_lines = n;
  return (lines);
}

/*
** Lists the sprites placed in the grid, at the center of their cells.
*/
static int    collect_props(t_parser *p)
{
  t_level     *level;
  const t_cell *cell;
  int         n;

  level = p->level;
  n = 0;
  for (int i = 0; i < level->size_x * level->size_y; i++)
    n += (level->cells[i].sprite >= 0);
  if (n == 0)
    return (0);
  level->props = SDL_malloc((size_t)n * sizeof(t_prop));
  if (!level->props)
    return (parse_error(p, "out of memory"));
  for (int x = 0; x < level->size_x; x++)
    for (int y = 0; y < level->size_y; y++)
    {
      cell = level_cell(level, x, y);
      if (cell->sprite < 0)
        continue;
      level->props[level->nb_props].x = x + 0.5;
      level->props[level->nb_props].y = y + 0.5;
      level->props[level->nb_props].sprite = cell->sprite;
      level->props[level->nb_props].item = cell->item;
      level->props[level->nb_props].amount = cell->amount;
      level->props[level->nb_props].dist = 0;
      level->nb_props++;
    }
  return (0);
}

/*
** Whether cell (x, y) is a wall of the level.
*/
static bool   is_wall(const t_level *level, int x, int y)
{
  const t_cell *cell;

  cell = level_cell(level, x, y);
  return (cell && cell->type == CELL_WALL);
}

/*
** Makes a closed door of the door cell (x, y). The way through it follows
** the axis along which it is not walled in: walls east and west (y - 1 and
** y + 1) make a way along x, walls north and south one along y.
*/
static int    make_door(t_parser *p, int x, int y)
{
  t_level     *level;
  t_cell      *cell;
  t_door      *door;
  bool        walls_y;
  bool        walls_x;

  level = p->level;
  p->line = p->map_line + x;
  walls_y = is_wall(level, x, y - 1) && is_wall(level, x, y + 1);
  walls_x = is_wall(level, x - 1, y) && is_wall(level, x + 1, y);
  if (walls_x == walls_y)
    return (parse_error(p, "the door at (%d, %d) must stand between two "
                        "walls on opposite sides, and only two", x, y));
  cell = level_cell(level, x, y);
  door = &level->doors[level->nb_doors];
  SDL_zerop(door);
  door->x = x;
  door->y = y;
  door->axis = walls_y ? 0 : 1;
  door->tex = cell->wall_tex[0];
  door->key = cell->amount;
  cell->wall_tex[0] = -1;
  cell->amount = 0;
  cell->door = level->nb_doors++;
  return (0);
}

/*
** Makes the doors of the door cells, all closed.
*/
static int    collect_doors(t_parser *p)
{
  t_level     *level;
  int         n;

  level = p->level;
  n = 0;
  for (int i = 0; i < level->size_x * level->size_y; i++)
    n += (level->cells[i].type == CELL_DOOR);
  if (n == 0)
    return (0);
  level->doors = SDL_malloc((size_t)n * sizeof(t_door));
  if (!level->doors)
    return (parse_error(p, "out of memory"));
  for (int x = 0; x < level->size_x; x++)
    for (int y = 0; y < level->size_y; y++)
      if (level_cell(level, x, y)->type == CELL_DOOR
          && make_door(p, x, y) != 0)
        return (-1);
  return (0);
}

/*
** Makes the mechanisms of the cells whose mech holds a tile character,
** from that tile's template, and points the cells to them. Each stairs
** gets its own copy of its level file name.
*/
static int    collect_mechs(t_parser *p)
{
  t_level     *level;
  t_cell      *cell;
  t_mech      *mech;
  int         n;
  int         c;

  level = p->level;
  n = 0;
  for (int i = 0; i < level->size_x * level->size_y; i++)
    n += (level->cells[i].mech >= 0);
  if (n == 0)
    return (0);
  level->mechs = SDL_malloc((size_t)n * sizeof(t_mech));
  if (!level->mechs)
    return (parse_error(p, "out of memory"));
  for (int x = 0; x < level->size_x; x++)
    for (int y = 0; y < level->size_y; y++)
    {
      cell = level_cell(level, x, y);
      if (cell->mech < 0)
        continue;
      c = cell->mech;
      mech = &level->mechs[level->nb_mechs];
      *mech = p->tile_mechs[c];
      mech->x = x;
      mech->y = y;
      cell->mech = level->nb_mechs++;
      if (p->tile_mechs[c].level_file)
      {
        mech->level_file = SDL_strdup(p->tile_mechs[c].level_file);
        if (!mech->level_file)
          return (parse_error(p, "out of memory"));
      }
    }
  return (0);
}

/*
** Adds the cell of link to the targets of the lever or plate mech: a door,
** which becomes linked, or a secret wall.
*/
static int    add_target(t_parser *p, t_mech *mech, const t_link *link)
{
  t_level     *level;
  const t_cell *to;

  level = p->level;
  to = level_cell(level, link->to_x, link->to_y);
  if (to->type == CELL_DOOR)
    level->doors[to->door].linked = true;
  else if (to->mech < 0 || level->mechs[to->mech].type != MECH_SECRET)
    return (parse_error(p, "a lever or a plate can only open doors and "
                        "secret walls, not (%d, %d)", link->to_x, link->to_y));
  if (mech->nb_targets == MAX_LINKS)
    return (parse_error(p, "more than %d targets", MAX_LINKS));
  mech->targets[mech->nb_targets++] = link->to_x * level->size_y + link->to_y;
  return (0);
}

/*
** Gives the teleporter mech the destination of link, a floor that no solid
** sprite blocks.
*/
static int    set_destination(t_parser *p, t_mech *mech, const t_link *link)
{
  t_level     *level;
  const t_cell *to;

  level = p->level;
  to = level_cell(level, link->to_x, link->to_y);
  if (mech->nb_targets > 0)
    return (parse_error(p, "the teleporter at (%d, %d) already has a "
                        "destination", mech->x, mech->y));
  if (to->type != CELL_FLOOR
      || (to->sprite >= 0 && level->sprite_solid[to->sprite]))
    return (parse_error(p, "a teleporter must lead to a floor, not to "
                        "(%d, %d)", link->to_x, link->to_y));
  mech->dest_x = link->to_x;
  mech->dest_y = link->to_y;
  mech->nb_targets = 1;
  return (0);
}

/*
** Resolves the links once the mechanisms are made, then checks that every
** teleporter has its destination.
*/
static int    resolve_links(t_parser *p)
{
  t_level     *level;
  const t_link *link;
  const t_cell *from;
  t_mech      *mech;
  int         ret;

  level = p->level;
  for (int i = 0; i < p->nb_links; i++)
  {
    link = &p->links[i];
    p->line = link->line;
    from = level_cell(level, link->from_x, link->from_y);
    if (!from || !level_cell(level, link->to_x, link->to_y))
      return (parse_error(p, "a link must join two cells of the map"));
    mech = from->mech >= 0 ? &level->mechs[from->mech] : NULL;
    if (mech && (mech->type == MECH_LEVER || mech->type == MECH_PLATE))
      ret = add_target(p, mech, link);
    else if (mech && mech->type == MECH_TELEPORT)
      ret = set_destination(p, mech, link);
    else
      ret = parse_error(p, "(%d, %d) is not a lever, a plate or a "
                        "teleporter", link->from_x, link->from_y);
    if (ret != 0)
      return (-1);
  }
  for (int i = 0; i < level->nb_mechs; i++)
  {
    mech = &level->mechs[i];
    p->line = p->map_line + mech->x;
    if (mech->type == MECH_TELEPORT && mech->nb_targets == 0)
      return (parse_error(p, "the teleporter at (%d, %d) has no destination",
                          mech->x, mech->y));
  }
  return (0);
}

/*
** Checks the start cell once the grid is read: a floor of the map that no
** solid sprite blocks.
*/
static int    check_start(t_parser *p)
{
  t_level     *level;
  const t_cell *start;

  level = p->level;
  if (!p->has_start)
    return (parse_error(p, "no start cell"));
  start = level_cell(level, level->start_x, level->start_y);
  if (!start || start->type != CELL_FLOOR)
    return (parse_error(p, "the start cell (%d, %d) is not a floor of the "
                        "map", level->start_x, level->start_y));
  if (start->sprite >= 0 && level->sprite_solid[start->sprite])
    return (parse_error(p, "the start cell (%d, %d) is blocked by a sprite",
                        level->start_x, level->start_y));
  return (0);
}

static int    parse_lines(t_parser *p, char **lines, int nb_lines)
{
  char        *words[MAX_WORDS];
  int         nb_words;

  for (int i = 0; i < nb_lines; i++)
  {
    p->line = i + 1;
    nb_words = split_words(lines[i], words);
    if (nb_words == 0 || words[0][0] == '#')
      continue;
    if (SDL_strcmp(words[0], "map") == 0 && nb_words == 1)
    {
      if (parse_grid(p, lines + i + 1, nb_lines - i - 1, i + 2) != 0
          || check_start(p) != 0 || collect_doors(p) != 0
          || collect_mechs(p) != 0 || resolve_links(p) != 0)
        return (-1);
      return (collect_props(p));
    }
    if (parse_directive(p, words, nb_words) != 0)
      return (-1);
  }
  return (parse_error(p, "no map"));
}

/*
** Fills level from the text of a level file; name is used in the error
** messages. On error, prints where and why and returns -1; the level must
** still be freed with free_level.
*/
int           parse_level(t_level *level, const char *name, const char *text)
{
  t_parser    p;
  char        *copy;
  char        **lines;
  int         nb_lines;
  int         ret;

  SDL_zero(p);
  SDL_zerop(level);
  level->exit = -1;
  level->name = SDL_strdup(name);
  p.level = level;
  p.name = name;
  copy = SDL_strdup(text);
  lines = copy ? split_lines(copy, &nb_lines) : NULL;
  if (!lines)
    ret = parse_error(&p, "out of memory");
  else
    ret = parse_lines(&p, lines, nb_lines);
  for (int i = 0; i < level->nb_textures; i++)
    SDL_free(p.texture_names[i]);
  for (int i = 0; i < level->nb_sprites; i++)
    SDL_free(p.sprite_names[i]);
  for (int c = 0; c < NB_TILE_CHARS; c++)
    SDL_free(p.tile_mechs[c].level_file);
  SDL_free(lines);
  SDL_free(copy);
  return (ret);
}

/*
** Loads the level file, relative to the executable's directory.
*/
int           load_level(t_level *level, const char *file)
{
  char        *path;
  char        *text;
  int         ret;

  SDL_zerop(level);
  level->exit = -1;
  if (SDL_asprintf(&path, "%s%s", get_base_path(), file) < 0)
  {
    fprintf(stderr, "Cannot build the path of %s\n", file);
    return (-1);
  }
  text = SDL_LoadFile(path, NULL);
  if (!text)
  {
    fprintf(stderr, "Cannot load %s (%s)\n", path, SDL_GetError());
    SDL_free(path);
    return (-1);
  }
  ret = parse_level(level, path, text);
  SDL_free(text);
  SDL_free(path);
  return (ret);
}

void          free_level(t_level *level)
{
  SDL_free(level->name);
  level->name = NULL;
  SDL_free(level->taken);
  level->taken = NULL;
  level->nb_taken = 0;
  SDL_free(level->cells);
  level->cells = NULL;
  for (int i = 0; i < level->nb_textures; i++)
  {
    SDL_free(level->texture_files[i]);
    level->texture_files[i] = NULL;
  }
  level->nb_textures = 0;
  for (int i = 0; i < level->nb_sprites; i++)
  {
    SDL_free(level->sprite_files[i]);
    level->sprite_files[i] = NULL;
    SDL_free(level->sprite_icons[i]);
    level->sprite_icons[i] = NULL;
  }
  level->nb_sprites = 0;
  SDL_free(level->props);
  level->props = NULL;
  level->nb_props = 0;
  SDL_free(level->doors);
  level->doors = NULL;
  level->nb_doors = 0;
  for (int i = 0; i < level->nb_mechs; i++)
    SDL_free(level->mechs[i].level_file);
  SDL_free(level->mechs);
  level->mechs = NULL;
  level->nb_mechs = 0;
  level->exit = -1;
}
