/* keymap.c - keys to commands. Movement is on the CardputerZero's printed arrows
   (Fn + F X Z C, or the arrow keys on a desktop); everything else follows NetHack. */
#include "keymap.h"
#include "core/game.h"
#include "platform/platform.h"
int keymap_command(int key) {
    switch (key) {
    case KEY_UP:      return CMD_FWD;
    case KEY_DOWN:    return CMD_BACK;
    case KEY_LEFT:    return CMD_TURN_L;
    case KEY_RIGHT:   return CMD_TURN_R;
    case KEY_S_LEFT:  case '[': return CMD_STRAFE_L;
    case KEY_S_RIGHT: case ']': return CMD_STRAFE_R;
    case ',': case 'g': return CMD_PICKUP;
    case KEY_ENTER: return CMD_USE;   /* pick up, else stairs, else open the door ahead; no Sym/Fn needed */
    case '.': return CMD_WAIT;                 /* rest */
    case 's': return CMD_SEARCH;
    case 'k': return CMD_KICK;
    case ';': case 'L': return CMD_LOOK;        /* farlook, on the square ahead */
    case ':': return CMD_LOOKHERE;
    case '<': return CMD_UP;
    case '>': return CMD_DOWN;
    case 'i': return CMD_INV;
    case 'd': return CMD_DROP;
    case 'e': return CMD_EAT;
    case 'q': return CMD_QUAFF;
    case 'r': return CMD_READ;
    case 't': return CMD_THROW;
    case 'w': return CMD_WIELD;
    case 'W': return CMD_WEAR;
    case 'T': return CMD_TAKEOFF;
    case '\\': return CMD_DISCO;
    case 'o': return CMD_OPEN;
    case 'c': return CMD_CLOSE;
    case 'F': return CMD_FIGHT;
    case 'h': return CMD_HISTORY;
    case KEY_TAB: return CMD_MINIMAP;
    case 'M': return CMD_FULLMAP;
    case 'S': case KEY_QUIT: return CMD_QUIT;
    /* 'O' (creatures as tiles or letters) is handled in main.c: it is a display option */
    case KEY_ESC: return CMD_NONE;   /* closes overlays */
    default: return CMD_ANYKEY;
    }
}
