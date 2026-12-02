/* core/talk.c - townsfolk and keyword conversation (Ultima-style). You type a topic and
   press Enter; Tab completes a topic you already know. A word in {braces} in a reply is
   a new topic: it is shown highlighted and added to what you know. Talking takes no time.
   All text here is our own. Names are placeholders while the premise is open. */
#include "game_int.h"
#include "rng.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

enum { TA_NONE, TA_BUY_FOOD, TA_DONATE };
typedef struct { const char *word, *reply; int act; } Topic;
#define MAX_TOPICS 12
typedef struct {
    const char *name, *title; int colour;
    const char *greet, *unknown;
    Topic topics[MAX_TOPICS];      /* 0 name, 1 job, 2 bye: known from the start */
} Npc;

#define FOOD_PRICE 8
#define HEAL_PRICE 10

static const Npc NPCS[] = {
    { "Marta", "keeper of the Lantern Inn", CLR_YELLOW,
      "\"Come in out of the wind. You'll be the one wearing the {mark}, then.\"",
      "\"Couldn't tell you, love.\"",
      { { "name", "\"Marta. I've kept the Lantern since my mother's time.\"", 0 },
        { "job", "\"Beds, ale, and {bread}. Mostly bread these days. Few travellers come this way now.\"", 0 },
        { "bye", "\"Mind the jackals on the moor.\"", 0 },
        { "mark", "\"The Tithe-mark. Keep your sleeve down. Some here would rather you'd never been chosen. Brother {Aldous} will tell you more.\"", 0 },
        { "bread", "\"Hard bread and smoked meat. Keeps a week on the road. Eight gold a ration. Say {buy} if you want one.\"", 0 },
        { "buy", "", TA_BUY_FOOD },
        { "aldous", "\"He keeps the shrine across the street. A kind man. Talks to his lamp.\"", 0 },
        { "cistern", "\"The old cistern past the river? Dry for a hundred years. Other things moved in.\"", 0 } } },
    { "Brother Aldous", "keeper of the shrine", CLR_BLUE,
      "\"You carry the {tithe}-mark. I have seen it twice before. Ask what you will, but ask quickly. The {lamp} is low.\"",
      "\"I have no answer to that.\"",
      { { "name", "\"Aldous. Brother, once, of a larger house than this.\"", 0 },
        { "job", "\"I keep the shrine and its lamp, and I {heal} those who come back hurt. Few do.\"", 0 },
        { "bye", "\"Go carefully.\"", 0 },
        { "tithe", "\"Every forty years the Vale sends one soul below. This time it is you. The {cistern} stair is where they go down.\"", 0 },
        { "cistern", "\"Beneath the ruin east of the river. The first steps are dry. Further down, I cannot say.\"", 0 },
        { "lamp", "\"It has burned since the last Tithe. When it goes out, we will know how you fared.\"", 0 },
        { "heal", "\"Lay ten gold on the altar and I will tend your wounds. Say {donate} if you wish it.\"", 0 },
        { "donate", "", TA_DONATE } } },
    { "Hobb", "warden of the gate", CLR_GREY,
      "\"Halt. Ah, it's you. They said you'd be along.\"",
      "\"Not my concern.\"",
      { { "name", "\"Hobb. I watch the gate, for what good it does.\"", 0 },
        { "job", "\"Keep the {beasts} out of town. The moor's your worry, not mine.\"", 0 },
        { "bye", "\"Off with you, then.\"", 0 },
        { "beasts", "\"Jackals mostly, this near town. Further out, worse. Stay on the {road} if you've any sense.\"", 0 },
        { "road", "\"East along the road, over the bridge, to the old ruin. That's the {cistern}. South it goes nowhere much any more.\"", 0 },
        { "cistern", "\"I don't go near it. Nobody does, except folk like you. And they don't come back.\"", 0 } } },
    { "Old Wenna", "who remembers", CLR_MAGENTA,
      "\"Sit, sit. My eyes aren't what they were, but I know a {tithe} face when I see one.\"",
      "\"Eh? Ask me something I'd know.\"",
      { { "name", "\"Wenna. Old Wenna, now. I was a girl at the last Tithe.\"", 0 },
        { "job", "\"I'm past jobs. I remember things. That's a job of sorts.\"", 0 },
        { "bye", "\"Come back and tell me what's down there.\"", 0 },
        { "tithe", "\"Forty years back they sent Corin, the smith's boy. He went down the {cistern} with a lamp and a good sword. We heard him singing on the stair a long while.\"", 0 },
        { "cistern", "\"There are doors below that won't open. Kick them if you must, but {search} the walls first. Not every way is a door.\"", 0 },
        { "search", "\"Corin said the old builders hid their passages. Feel along the stone. Patience finds them.\"", 0 } } },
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
int npc_topics(const Game *g, const char **words, int max) {
    const Npc *n = cur(g); int k = 0;
    if (!n) return 0;
    uint32_t known = g->talk_known[g->mon[g->talk_mon].npc - 1];
    for (int i = 0; i < MAX_TOPICS && n->topics[i].word && k < max; i++)
        if (known >> i & 1) words[k++] = n->topics[i].word;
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

void talk_start(Game *g, Monster *m) {
    m->facing = (g->facing + 2) & 3;             /* they turn to face you */
    g->ui_mode = UI_TALK;
    g->talk_mon = (int)(m - g->mon);
    g->talk_in[0] = 0;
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
    }
}

/* exact topic, else a unique one it starts (3+ letters), else the first four letters (Ultima) */
static int find_topic(const Npc *n, const char *in) {
    size_t len = strlen(in);
    int hit = -1, hits = 0;
    for (int i = 0; i < MAX_TOPICS && n->topics[i].word; i++) if (!strcasecmp(in, n->topics[i].word)) return i;
    if (len >= 3) for (int i = 0; i < MAX_TOPICS && n->topics[i].word; i++)
        if (!strncasecmp(in, n->topics[i].word, len)) { hit = i; hits++; }
    if (hits == 1) return hit;
    if (len >= 4) for (int i = 0; i < MAX_TOPICS && n->topics[i].word; i++)
        if (strlen(n->topics[i].word) >= 4 && !strncasecmp(in, n->topics[i].word, 4)) return i;
    return -1;
}

void talk_key(Game *g, int ch) {
    const Npc *n = cur(g);
    if (!n) { g->ui_mode = UI_NONE; return; }
    int id = g->mon[g->talk_mon].npc - 1;
    size_t len = strlen(g->talk_in);
    if (ch == 27) { end_talk(g, "You take your leave."); return; }
    if (ch == 8 || ch == 127) { if (len) g->talk_in[len - 1] = 0; return; }
    if (ch == 9) {                                /* complete to the next known topic that fits */
        const char *words[MAX_TOPICS]; int k = npc_topics(g, words, MAX_TOPICS);
        int start = 0;
        for (int i = 0; i < k; i++) if (!strcasecmp(words[i], g->talk_in)) start = i + 1;
        for (int j = 0; j < k; j++) {
            const char *w = words[(start + j) % k];
            if (start ? 1 : !strncasecmp(w, g->talk_in, len)) {
                snprintf(g->talk_in, sizeof g->talk_in, "%s", w); return;
            }
        }
        return;
    }
    if (ch == 13 || ch == 10) {
        if (!len) return;
        int t = find_topic(n, g->talk_in);
        g->talk_in[0] = 0;
        if (t < 0) { say(g, n->unknown); return; }
        g->talk_known[id] |= 1u << t;
        if (t == 2) { end_talk(g, n->topics[2].reply); return; }
        if (n->topics[t].act) act(g, n->topics[t].act);
        else say(g, n->topics[t].reply);
        return;
    }
    if (isalpha(ch) && len < TALK_IN) { g->talk_in[len] = (char)tolower(ch); g->talk_in[len + 1] = 0; }
}
