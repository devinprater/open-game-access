// psp-tt-live-proof-main.cpp — live proof for the DBZ: Tenkaichi Tag Team adapter.
//
// Boots the real game in the real core through the production PokeCore path (the
// same PPSSPP embedding the app uses), attaches the registry "dbztt" adapter to
// live RAM, and reports what it says: attach/ready and the spoken answers to
// WhereAmI, Status, DumpState and a menu command.
//
// The synthetic-RAM host test (Core/dbztt_adapter_test.cpp) proves the adapter
// logic, and scripts/dbztt-live-proof.cpp proves it against a live RAM dump; this
// proves the adapter is reached and speaks inside the shipped-core boot path.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pokecore.h"
#include "adapter.h"

static std::vector<std::string> g_say;
static std::vector<std::string> g_log;

static void OnSpeak(const char *text, bool /*interrupt*/, void * /*userdata*/) {
    if (text && *text) {
        g_say.push_back(text);
        printf("LIVE-SAY: %s\n", text);
    }
}

static void OnLog(const char *text, void * /*userdata*/) {
    if (text && *text) {
        g_log.push_back(text);
        if (strstr(text, "dbztt") || strstr(text, "DBZTT")) printf("LIVE-LOG: %s\n", text);
    }
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: %s <image> <savedir> <frame-cap> [state]\n", argv[0]);
        return 2;
    }
    const char *image = argv[1];
    const char *savedir = argv[2];
    int cap = atoi(argv[3]);
    if (cap <= 0) cap = 600;
    const char *resume = (argc == 5) ? argv[4] : nullptr;

    PokeCore *core = poke_create();
    if (!core) { fprintf(stderr, "LIVE-FAIL: no core\n"); return 1; }
    poke_set_speech_callback(core, OnSpeak, nullptr);
    poke_set_log_callback(core, OnLog, nullptr);
    if (!poke_load_rom(core, image, savedir)) {
        fprintf(stderr, "LIVE-FAIL: load: %s\n", poke_last_error(core));
        return 1;
    }
    const char *id = poke_adapter_id(core);
    const char *name = poke_adapter_name(core);
    printf("LIVE: adapter id=%s name=%s code=%s\n",
           id ? id : "(none)", name ? name : "(none)", poke_game_code(core));
    if (!id || strcmp(id, "dbztt") != 0) {
        fprintf(stderr, "LIVE-FAIL: wrong adapter\n");
        poke_destroy(core);
        return 1;
    }

    auto fail = [&](const char *msg) {
        fprintf(stderr, "LIVE-FAIL: %s\n", msg);
        poke_stop(core);
        poke_destroy(core);
        return 1;
    };

    if (!poke_start(core)) return fail(poke_last_error(core));
    if (resume && !poke_load_state(core, resume)) return fail(poke_last_error(core));

    int frames = 0, ready_frame = -1;
    while (frames < cap && poke_frame(core)) {
        frames++;
        if (frames % 120 == 0) { printf("LIVE: frame %d\n", frames); fflush(stdout); }
        if (frames >= 2 && poke_adapter_ready(core)) { ready_frame = frames; break; }
    }
    if (ready_frame < 0) {
        printf("LIVE: frames=%d ready never true\n", frames);
        return fail("adapter never ready");
    }
    printf("LIVE: adapter ready at frame %d\n", ready_frame);

    // Entry announcement (frame watch) plus the on-demand commands.
    poke_frame(core); frames++;
    g_say.clear();
    bool wai = poke_command(core, (int) oga::Command::WhereAmI);
    bool st  = poke_command(core, (int) oga::Command::Status);
    bool dmp = poke_command(core, (int) oga::Command::DumpState);
    bool mnu = poke_command(core, (int) oga::Command::MenuNext);
    printf("LIVE: whereami=%d status=%d dump=%d menunext=%d say_lines=%zu\n",
           (int) wai, (int) st, (int) dmp, (int) mnu, g_say.size());
    if (!wai || g_say.empty()) return fail("WhereAmI produced no speech");

    printf("LIVE-PASS: live RAM attaches, readies, and answers\n");
    poke_stop(core);
    poke_destroy(core);
    return 0;
}
