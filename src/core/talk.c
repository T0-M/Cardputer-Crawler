/* core/talk.c - townsfolk and conversation. You pick what to say from a list (a number
   key, or Up/Down and Enter). A word in {braces} in a reply is shown highlighted and adds
   a new line to the list. Talking takes no time.
   All text here is our own. Names are placeholders while the premise is open. */
#include "game_int.h"
#include "rng.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

enum { TA_NONE, TA_BUY_FOOD, TA_DONATE, TA_BUY_RETURN, TA_IDENTIFY };
typedef struct { const char *word, *ask, *reply; int act; } Topic;   /* ask: what you say */
#define MAX_TOPICS 12
typedef struct {
    const char *name, *title; int colour;
    const char *greet, *unknown;
    Topic topics[MAX_TOPICS];      /* 0 name, 1 job, 2 bye: known from the start */
} Npc;

#define FOOD_PRICE 8
#define HEAL_PRICE 10
#define RETURN_PRICE 25
#define IDENT_PRICE 15

static const Npc NPCS[] = {
    { "Marta", "keeper of the Lantern Inn", CLR_YELLOW,
      "\"Come in out of the wind. You'll be the one wearing the {mark}, then.\"",
      "\"Couldn't tell you, love.\"",
      { { "name", "What's your name?", "\"Marta. I've kept the Lantern since my mother's time.\"", 0 },
        { "job", "What do you do here?", "\"Beds, ale, and {bread}. Mostly bread these days. Few travellers come this way now.\"", 0 },
        { "bye", "Farewell.", "\"Mind the jackals on the moor.\"", 0 },
        { "mark", "What mark?", "\"The Tithe-mark. Keep your sleeve down. Some here would rather you'd never been chosen. Brother {Aldous} will tell you more.\"", 0 },
        { "bread", "Tell me about the bread.", "\"Hard bread and smoked meat. Keeps a week on the road. Eight gold a {ration}, if you want one.\"", 0 },
        { "ration", "I'll buy a ration. (8 gold)", "", TA_BUY_FOOD },
        { "aldous", "Who is Aldous?", "\"He keeps the shrine across the street. A kind man. Talks to his lamp.\"", 0 },
        { "cistern", "What do you know of the cistern?", "\"The old cistern past the river? Dry for a hundred years. Other things moved in.\"", 0 } } },
    { "Brother Aldous", "keeper of the shrine", CLR_BLUE,
      "\"You carry the {tithe}-mark. I have seen it twice before. Ask what you will, but ask quickly. The {lamp} is low.\"",
      "\"I have no answer to that.\"",
      { { "name", "What's your name?", "\"Aldous. Brother, once, of a larger house than this.\"", 0 },
        { "job", "What do you do here?", "\"I keep the shrine and its lamp. I {heal} those who come back hurt, and I bless scrolls of {return} for those who mean to come back at all.\"", 0 },
        { "bye", "Farewell.", "\"Go carefully.\"", 0 },
        { "tithe", "Tell me about the Tithe.", "\"Every forty years the Vale sends one soul below. This time it is you. The {cistern} stair is where they go down.\"", 0 },
        { "cistern", "What do you know of the cistern?", "\"Beneath the ruin east of the river. The first steps are dry. Further down, I cannot say.\"", 0 },
        { "lamp", "What lamp?", "\"It has burned since the last Tithe. When it goes out, we will know how you fared.\"", 0 },
        { "heal", "You heal people?", "\"Lay ten gold on the {altar} and I will tend your wounds.\"", 0 },
        { "altar", "Please tend my wounds. (10 gold)", "", TA_DONATE },
        { "return", "I'd like a scroll of return. (25 gold)", "", TA_BUY_RETURN } } },
    { "Hobb", "warden of the gate", CLR_GREY,
      "\"Halt. Ah, it's you. They said you'd be along.\"",
      "\"Not my concern.\"",
      { { "name", "What's your name?", "\"Hobb. I watch the gate, for what good it does.\"", 0 },
        { "job", "What do you do here?", "\"Keep the {beasts} out of town. The moor's your worry, not mine.\"", 0 },
        { "bye", "Farewell.", "\"Off with you, then.\"", 0 },
        { "beasts", "What beasts?", "\"Jackals mostly, this near town. Further out, worse. Stay on the {road} if you've any sense.\"", 0 },
        { "road", "Where does the road go?", "\"East along the road, over the bridge, to the old ruin. That's the {cistern}. South it goes nowhere much any more.\"", 0 },
        { "cistern", "What do you know of the cistern?", "\"I don't go near it. Nobody does, except folk like you. And they don't come back.\"", 0 } } },
    { "Old Wenna", "who remembers", CLR_MAGENTA,
      "\"Sit, sit. My eyes aren't what they were, but I know a {tithe} face when I see one.\"",
      "\"Eh? Ask me something I'd know.\"",
      { { "name", "What's your name?", "\"Wenna. Old Wenna, now. I was a girl at the last Tithe.\"", 0 },
        { "job", "What do you do here?", "\"I'm past jobs. I remember things. Bring me what you've {found} down there and I'll tell you what it is. For a coin or two.\"", 0 },
        { "bye", "Farewell.", "\"Come back and tell me what's down there.\"", 0 },
        { "tithe", "Tell me about the Tithe.", "\"Forty years back they sent Corin, the smith's boy. He went down the {cistern} with a lamp and a good sword. We heard him singing on the stair a long while.\"", 0 },
        { "cistern", "What do you know of the cistern?", "\"There are doors below that won't open. Kick them if you must, but {search} the walls first. Not every way is a door.\"", 0 },
        { "found", "Can you tell me what this is? (15 gold)", "", TA_IDENTIFY },
        { "search", "How do I find hidden ways?", "\"Corin said the old builders hid their passages. Feel along the stone. Patience finds them.\"", 0 } } },
};
#define N_NPC ((int)(sizeof NPCS / sizeof NPCS[0]))

const char *npc_label(int npc) { return npc >= 1 && npc <= N_NPC ? NPCS[npc - 1].name : "someone"; }
int npc_colour(int npc) { return npc >= 1 && npc <= N_NPC ? NPCS[npc - 1].colour : CLR_GREY; }

static const Npc *cur(const Game *g) {
    if (g->ui_mode != UI_TALK) return NULL;
    int n = g->mon[g->talk_mon].npc;
    return n >= 1 && n <= N_NPC ? &NPCS[n - 1] : NULL;
}
const char *npc_name(const Game *g) {
    static char buf[MSG_LEN];
    const Npc *n = cur(g);
    if (!n) return "";
    snprintf(buf, sizeof buf, "%s, %s", n->name, n->title);
    return buf;
}
/* what you can say now: new things first (in the order you learned of them), then what
   you've asked before, then goodbye. Returns how many; ids[] gets the topic numbers. */
static int options(const Game *g, int *ids, int max) {
    const Npc *n = cur(g); int k = 0;
    if (!n) return 0;
    int id = g->mon[g->talk_mon].npc - 1;
    uint32_t known = g->talk_known[id], asked = g->talk_asked[id];
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < MAX_TOPICS && n->topics[i].word && k < max; i++) {
            if (i == 2 || !(known >> i & 1)) continue;
            int was = (asked >> i & 1) && !n->topics[i].act;      /* services stay up front */
            if (was == pass) ids[k++] = i;
        }
    if (k < max) ids[k++] = 2;
    return k;
}
int npc_options(const Game *g, const char **lines, uint8_t *fresh, int max) {
    const Npc *n = cur(g);
    int ids[MAX_TOPICS], k = options(g, ids, max < MAX_TOPICS ? max : MAX_TOPICS);
    uint32_t asked = n ? g->talk_asked[g->mon[g->talk_mon].npc - 1] : 0;
    for (int i = 0; i < k; i++) { lines[i] = n->topics[ids[i]].ask; fresh[i] = ids[i] != 2 && (!(asked >> ids[i] & 1) || n->topics[ids[i]].act); }
    return k;
}

/* show a reply; any {topic} in it becomes known */
static void say(Game *g, const char *text) {
    const Npc *n = cur(g);
    int id = g->mon[g->talk_mon].npc - 1;
    snprintf(g->talk_reply, sizeof g->talk_reply, "%s", text);
    for (const char *p = text; (p = strchr(p, '{')) != NULL; p++) {
        const char *e = strchr(p, '}');
        if (!e) break;
        for (int i = 0; i < MAX_TOPICS && n->topics[i].word; i++) {
            size_t len = strlen(n->topics[i].word);
            if ((size_t)(e - p - 1) == len && !strncasecmp(p + 1, n->topics[i].word, len)) g->talk_known[id] |= 1u << i;
        }
    }
}

void talk_resume(Game *g, const char *reply) {
    g->ui_mode = UI_TALK;
    say(g, reply);
}
void talk_start(Game *g, Monster *m) {
    m->facing = (g->facing + 2) & 3;             /* they turn to face you */
    g->ui_mode = UI_TALK;
    g->talk_mon = (int)(m - g->mon);
    g->talk_sel = 0;
    g->talk_known[m->npc - 1] |= 7;              /* name, job, bye */
    say(g, NPCS[m->npc - 1].greet);
}

static void end_talk(Game *g, const char *farewell) {
    g->ui_mode = UI_NONE;
    pline(g, "%s", farewell);
}

static void act(Game *g, int what) {
    if (what == TA_BUY_FOOD) {
        if (g->gold < FOOD_PRICE) { say(g, "\"That's eight gold, love, and you haven't got it.\""); return; }
        Obj o = mkobj_type(g, O_FOOD_RATION);
        o.buc = BUC_UNCURSED; o.quan = 1;
        if (inv_add(g, &o) < 0) { say(g, "\"Your pack's full. Make some room first.\""); return; }
        g->gold -= FOOD_PRICE;
        say(g, "\"There you are. Eight gold. Eat it before it eats you.\"");
    } else if (what == TA_DONATE) {
        if (g->hp >= g->hpmax && !g->sick) { say(g, "\"You are whole. Keep your gold for the road.\""); return; }
        if (g->gold < HEAL_PRICE) { say(g, "\"Ten gold, and you have less. Come back when you can.\""); return; }
        g->gold -= HEAL_PRICE;
        g->hp = g->hpmax; g->sick = 0;
        say(g, "\"Hold still.\" Warmth spreads through your wounds. You feel much better.");
    } else if (what == TA_BUY_RETURN) {
        if (g->gold < RETURN_PRICE) { say(g, "\"Twenty-five gold. The ink is dear, and you have less.\""); return; }
        Obj o = mkobj_type(g, O_SCR_RETURN);
        o.buc = BUC_UNCURSED; o.bknown = 1; o.quan = 1;
        if (inv_add(g, &o) < 0) { say(g, "\"You have no room for it. Make some.\""); return; }
        g->gold -= RETURN_PRICE; g->oknown[O_SCR_RETURN] = 1;
        say(g, "\"Read it where you stand and you will be here, by the shrine. A gate will wait where you read it, to take you back.\"");
    } else if (what == TA_IDENTIFY) {
        if (!unknown_items(g)) { say(g, "\"You've nothing I can't see plain already.\""); return; }
        if (g->gold < IDENT_PRICE) { say(g, "\"Fifteen gold, dear. Come back when you have it.\""); return; }
        g->ui_mode = UI_NONE;
        identify_prompt(g, IDENT_PRICE);
    }
}

static void choose(Game *g, int t) {
    const Npc *n = cur(g);
    int id = g->mon[g->talk_mon].npc - 1;
    g->talk_asked[id] |= 1u << t;
    g->talk_sel = 0;
    if (t == 2) { end_talk(g, n->topics[2].reply); return; }
    if (n->topics[t].act) act(g, n->topics[t].act);
    else say(g, n->topics[t].reply);
}

/* Up/Down (or Fn+F/X) move the pointer, Enter says the line; 1-9 say a line at once */
void talk_key(Game *g, int cmd, int ch) {
    const Npc *n = cur(g);
    if (!n) { g->ui_mode = UI_NONE; return; }
    int ids[MAX_TOPICS], k = options(g, ids, MAX_TOPICS);
    if (ch == 27) { end_talk(g, "You take your leave."); return; }
    if (cmd == CMD_FWD || cmd == CMD_TURN_L || cmd == CMD_STRAFE_L) { g->talk_sel = (g->talk_sel + k - 1) % k; return; }
    if (cmd == CMD_BACK || cmd == CMD_TURN_R || cmd == CMD_STRAFE_R) { g->talk_sel = (g->talk_sel + 1) % k; return; }
    if (ch >= '1' && ch <= '9') { if (ch - '1' < k) choose(g, ids[ch - '1']); return; }
    if (ch == 13 || ch == 10 || ch == ' ') { if (g->talk_sel < k) choose(g, ids[g->talk_sel]); return; }
}
