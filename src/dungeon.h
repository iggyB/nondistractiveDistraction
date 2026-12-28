/* The dungeon behind both dungeon themes: a hero who explores it on their own.
 * Positions are in tiles.
 *
 * CPU load is how many monsters there are. Download is treasure, upload is spells,
 * memory in use is how full the backpack is, and disk traffic opens doors. */
#ifndef DUNGEON_H
#define DUNGEON_H

#include "theme.h"

#define MAPW 96
#define MAPH 60
#define MAX_MONSTERS 24
#define MAX_ITEMS 24
#define MAX_SPELLS 16
#define MAX_BURSTS 24
#define PACK 12                     /* places in the backpack */
#define NLOOKS 6                    /* kinds of dungeon, one per depth */

enum { ROCK, WALL, FLOOR, DOOR, POOL, PILLAR, STAIRS };
enum { RAT, BAT, SLIME, SPIDER, SKELETON, GOBLIN, GHOST, OGRE, NMONSTERS };
enum { COINS, GEM, POTION, SCROLL, CHEST, NITEMS };
enum { FIRE, ICE, SPARK, NSPELLS };

typedef struct {
    uint8_t tile;
    bool    seen;                   /* the hero remembers it */
    float   light;                  /* 0..1, now */
    float   open, hold;             /* doors: how far open, and for how long */
} Spot;

typedef struct {
    int   tx, ty, type, hp, id;     /* tx, ty: the tile; x, y: on the way there */
    float x, y, wait, hurt;
    bool  alive;
} Monster;

typedef struct { int x, y, type; float age; bool alive; } Item;
typedef struct { float x, y, vx, vy, life; int type; bool alive; } Spell;
typedef struct { float x, y, age; int type; } Burst;

typedef struct {
    char  name[32];
    int   tx, ty, way;              /* way: 1 = facing right, -1 = left */
    float x, y, wait, swing, hurt;
    float hp, dead;                 /* dead: seconds since, or -1 */
    int   aim_x, aim_y;             /* the last blow, for drawing it */
    int   gold, kills;
} Hero;

typedef struct {
    Spot    map[MAPH][MAPW];
    int     depth, look, spots;     /* spots: number of tiles to explore */
    float   clock, here;            /* here: seconds on this level */
    float   cam_x, cam_y;           /* the tile in the middle of the screen */
    float   pack;                   /* how full the backpack is, 0..1 */
    Hero    hero;
    Monster monster[MAX_MONSTERS];
    Item    item[MAX_ITEMS];
    Spell   spell[MAX_SPELLS];
    Burst   burst[MAX_BURSTS];
} Dungeon;

extern Dungeon dungeon;

#define HERO_HP 30

void dungeon_init(void);

/* reach_x, reach_y: how far the torch shines. */
void dungeon_step(const Stats *s, float dt, float reach_x, float reach_y);

/* Any tile, also outside the map. */
const Spot *dungeon_spot(int x, int y);

int dungeon_caption(char *buf, size_t size);

#endif
