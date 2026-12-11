#ifndef HKL_STORE_SELECTION_H
#define HKL_STORE_SELECTION_H
#include <stddef.h>

/* Detection must be from the existing verified scanner, not guesses.
 * Unknown/ambiguous results cannot produce a destructive action. */
enum hkl_store_presence { HKL_UNKNOWN = -1, HKL_ABSENT = 0, HKL_PRESENT = 1 };
enum hkl_store_action { HKL_BLOCKED = -1, HKL_NOOP = 0, HKL_INSTALL, HKL_CHECK_UPDATE, HKL_REMOVE, HKL_UPDATE };
enum hkl_store_release_state {
    HKL_RELEASE_UNKNOWN = 0,
    HKL_RELEASE_CURRENT,
    HKL_RELEASE_NEWER_VERIFIED,
    HKL_RELEASE_INSTALL_VERIFIED
};
struct hkl_store_selection {
    enum hkl_store_presence presence;
    int selected;
};
static inline struct hkl_store_selection hkl_store_initial(enum hkl_store_presence presence) {
    struct hkl_store_selection row = { presence, presence == HKL_PRESENT };
    return row;
}
static inline int hkl_store_toggle(struct hkl_store_selection *row) {
    if (!row || (row->presence != HKL_PRESENT && row->presence != HKL_ABSENT)) return -1;
    row->selected = !row->selected;
    return 0;
}
static inline enum hkl_store_action hkl_store_plan(const struct hkl_store_selection *row) {
    if (!row || (row->presence != HKL_PRESENT && row->presence != HKL_ABSENT))
        return HKL_BLOCKED;
    if (row->presence == HKL_PRESENT)
        return row->selected ? HKL_CHECK_UPDATE : HKL_REMOVE;
    return row->selected ? HKL_INSTALL : HKL_NOOP;
}
/* Caller must independently establish authorized distribution, exact version
 * and trusted artifact integrity. No download or filesystem operation here.
 * Unknown releases cannot trigger installation or update. */
static inline enum hkl_store_action hkl_store_plan_verified(
        const struct hkl_store_selection *row, enum hkl_store_release_state release) {
    enum hkl_store_action action = hkl_store_plan(row);
    if (action == HKL_CHECK_UPDATE) {
        if (release == HKL_RELEASE_CURRENT) return HKL_NOOP;
        if (release == HKL_RELEASE_NEWER_VERIFIED) return HKL_UPDATE;
        return HKL_BLOCKED;
    }
    if (action == HKL_INSTALL)
        return release == HKL_RELEASE_INSTALL_VERIFIED ? HKL_INSTALL : HKL_BLOCKED;
    return action;
}
/* Approved store roster. Identity metadata must be verified before an
 * installer can inspect or change any files. No inferred IDs or asset names. */
struct hkl_store_definition {
    const char *name;
    const char *repository;
    const char *title_id;
    const char *asset;
};
static const struct hkl_store_definition hkl_store_roster[] = {
    {"Orbit Store", "saawant12/orbit-store-ps5", "PPSA99177", "PPSA99177.ffpkg"},
    {"Overdrive", "MyLuxy/overdrive", "PPSA99058", "Overdrive.exfat"},
    {"BlackBox", "D3ATHLY/blackbox", "PPSA11453", "PPSA11453.exfat"},
    {"Prospero Store", "darkxex/ProsperoStore", "PPSA99000", "PPSA99000.zip"},
    {"Padrino Store", "B4ckd0orl/Padrino-Store", "PPSA99059", "PadrinoStore.exfat"},
    {"Jobee's Lair Homebrew", "JVK3R/JobeesLair-Homebrew", "PPSA99472", "JobeesLair-Homebrew.exfat"},
    {"JB_STORE", "Yahballon/JB_STORE", NULL, NULL}
};
#define HKL_STORE_COUNT (sizeof(hkl_store_roster) / sizeof(hkl_store_roster[0]))
static inline int hkl_store_has_identity(const struct hkl_store_definition *store) {
    return store && store->title_id && *store->title_id && store->asset && *store->asset;
}
static inline enum hkl_store_action hkl_store_plan_for(
        const struct hkl_store_definition *store,
        const struct hkl_store_selection *row,
        enum hkl_store_release_state release) {
    if (!hkl_store_has_identity(store)) return HKL_BLOCKED;
    return hkl_store_plan_verified(row, release);
}
/* Application requires explicit confirmation, a fresh identity check and
 * the existing recovery transaction. Planning itself does not mutate files. */
#endif
