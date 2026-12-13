/* korz-epaper: &buddy <command>   (needs #include <dt-bindings/korz/buddy.h>) */
#pragma once

#define BUDDY_MOOD   0 /* show the eyes with the next mood; after the last mood the normal screen */
#define BUDDY_OFF    1 /* no eyes on their own any more (until BUDDY_ON) */
#define BUDDY_ON     2
#define BUDDY_TOGGLE 3
