/* Pure, testable state transition rules. No native writes. */
enum Decision {
    CH_NONE, CH_HOME, CH_ELSE, CH_CANCEL, CH_CUSTOM
};
enum Screen {
    SC_INITIAL, SC_LIST, SC_REOPEN, SC_VALIDATING, SC_FINAL
};
typedef struct {
    int active, closed, wait_seen, released, decision, screen, selected, redirected, warp_seen, arrival_approval;
    unsigned reads;
} DogState;
static void dog_state_begin(DogState *d) {
    *d = (DogState) {
        .active = 1, .screen = SC_INITIAL, .selected = -1
    };
}
static int dog_state_menu_closed(DogState *d) {
    if (d->decision == CH_ELSE) {
        d->screen = SC_LIST;
        d->decision = CH_NONE;
        return 1;
    }
    d->screen = SC_FINAL;
    if (d->decision != CH_HOME) d->decision = CH_CANCEL;
    return 0;
}
static void dog_state_list_closed(DogState *d, int chosen) {
    if (chosen >= 0) {
        d->selected = chosen;
        d->screen = SC_VALIDATING;
    }
    else {
        d->screen = SC_REOPEN;
        d->decision = CH_NONE;
    }
}
static void dog_state_validate(DogState *d, int valid) {
    d->decision = valid ? CH_CUSTOM:CH_CANCEL;
    d->screen = SC_FINAL;
}
static int dog_state_can_release(const DogState *d) {
    return d->active && d->closed && d->wait_seen && d->screen == SC_FINAL &&
    (d->decision == CH_HOME || d->decision == CH_CUSTOM || d->decision == CH_CANCEL);
}
