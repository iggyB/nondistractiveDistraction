#include "themes.h"

#include "gfx.h"
#include "noise.h"

const ThemeEntry themes[] = {
    { "city", "night city: windows are CPU cores, cars are network traffic, trains are disk",
      &theme_city, &uni_city },
    { "mountains", "mountains: CPU is the weather, download is snow or rain, the lake is memory",
      &theme_mountains, &uni_mountains },
    { "shooter", "space shooter: download sends enemies, upload fires, CPU sets the pace",
      &theme_shooter, &uni_shooter },
    { "plasma", "abstract plasma: CPU is heat, network traffic is ripples",
      &theme_plasma, &uni_plasma },
    { "kart", "kart race: CPU is speed, download is coins and gifts, upload is shots fired",
      &theme_kart, &uni_kart },
    { "aquarium", "aquarium: fish are CPU cores, download is food, upload is bubbles, disk is crabs",
      &theme_aquarium, &uni_aquarium },
    { "world", "history of a small planet: CPU is progress, memory is people, disk is building",
      &theme_world, &uni_world },
    { "dungeon", "dungeon: CPU is monsters, download is treasure, upload is spells, memory is the pack",
      &theme_dungeon, &uni_dungeon },
    { "dream", "a dreaming machine: CPU is restlessness, download is new dreams, disk is the eyes",
      &theme_dream, &uni_dream },
    { "station", "space station: a module per core, download is ships docking, upload is launches",
      &theme_station, &uni_station },
    { "volcano", "volcano island: CPU is the eruption, memory is the tide, download is rain",
      &theme_volcano, &uni_volcano },
    { "desktop", "a busy desktop: CPU is the typing, memory is open windows, disk is the compiler",
      &theme_desktop, &uni_desktop },
    { "earth", "the real Earth: satellites are CPU cores, upload is rockets, download is capsules",
      &theme_earth, &uni_earth },
    { "dna", "a DNA strand being read, with your computer's numbers written in it: CPU is speed",
      &theme_dna, &uni_dna },
};
const int nthemes = sizeof themes / sizeof *themes;
_Static_assert(sizeof themes / sizeof *themes <= MAX_THEMES, "raise MAX_THEMES");

void cover(Canvas *c, float amount, bool unicode)
{
    for (int i = 0; i < c->w * c->h; i++) {
        Cell *p = &c->cells[i];
        if (unicode) {
            if (p->fg & COLOUR_RGB) p->fg = COLOUR_RGB | dim(p->fg & 0xffffff, 1 - amount);
            if (p->bg & COLOUR_RGB) p->bg = COLOUR_RGB | dim(p->bg & 0xffffff, 1 - amount);
        } else if (hash(i % c->w, i / c->w) < amount) {
            *p = (Cell){ ' ', 0, 0 };
        }
    }
}
