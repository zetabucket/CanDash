#include "dash_poll.h"

#include "faults.h"
#include "limit_watch.h"

namespace dash {

void buildPollList(const DashConfig& cfg, int page, SdoPoller& poller) {
    poller.clear();
    if (page < 0 || page >= kPages) page = 0;
    for (const TileCfg& t : cfg.pages[page].tiles)
        if (t.paramId) poller.subscribe(t.paramId, ratePeriodMs(t.rate));
    poller.subscribe(kIdOpmode, 250);
    poller.subscribe(kIdLasterr, 500);
    poller.subscribe(kIdIdc, 100);
    // Limit watch: every watched value at 2 Hz and the ZombieVerter's own limit settings every 2 s,
    // whatever page is showing (about 22 extra requests/s).
    for (const LimitRule& r : kLimitRules) {
        poller.subscribe(r.valueId, 500);
        poller.subscribe(r.limitId, 2000);
    }
    // RX7 fault interface: active masks and ContStat at 4 Hz, the check-enabled masks every 2 s.
    poller.subscribe(kIdFltRed, 250);
    poller.subscribe(kIdFltAmber, 250);
    poller.subscribe(kIdContStat, 250);
    poller.subscribe(kIdFltRedEn, 2000);
    poller.subscribe(kIdFltAmbEn, 2000);
    if (cfg.settings.movingParamId) poller.subscribe(cfg.settings.movingParamId, 250);
}

}  // namespace dash
