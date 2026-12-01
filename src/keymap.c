#include "keymap.h"
#include "core/game.h"
#include "platform/platform.h"
int keymap_command(int key) {
    switch (key) {
    case ';': case KEY_UP:    return CMD_FWD;
    case '.': case KEY_DOWN:  return CMD_BACK;
    case ',': case KEY_LEFT:  return CMD_TURN_L;
    case '/': case KEY_RIGHT: return CMD_TURN_R;
    case 'l':                 return CMD_STRAFE_L;
    case '\'':                return CMD_STRAFE_R;
    case 'o': return CMD_OPEN;
    case 'c': return CMD_CLOSE;
    case 's': return CMD_WAIT;
    case 'L': return CMD_LOOK;
    case 'F': return CMD_FIGHT;
    case 'h': return CMD_HISTORY;
    case KEY_TAB: return CMD_MINIMAP;
    case 'M': return CMD_FULLMAP;
    case 'S': case KEY_QUIT: return CMD_QUIT;
    case KEY_ESC: return CMD_NONE;   /* closes overlays */
    default: return CMD_ANYKEY;
    }
}
