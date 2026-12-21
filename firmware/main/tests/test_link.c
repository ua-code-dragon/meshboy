/* Meshtastic client against the simulated radio */
#include "unit.h"
#include "core/pbuf.h"

static bool ready0(void) { return mtc_ready(&unit(0)->c.mt); }

static void connects(void)
{
    unit_reset(2, 0, 0, 1);
    CHECK(run_until(ready0, 5000));
    mtc_t *m = &unit(0)->c.mt;
    CHECK(m->r.node == NODE[0] && !strcmp(m->r.fw, "2.6.5.0d800b7"));
    CHECK(m->r.region == 0 && m->r.hop_limit == 3 && m->r.use_preset && m->r.tx_enabled);
    CHECK(m->r.psk_len == 1 && m->r.psk[0] == 1 && m->r.ch_name[0] == 0);
    CHECK(m->r.serial_enabled && m->r.serial_rxd == 18 && m->r.serial_txd == 8 &&
          m->r.serial_mode == 2 && m->r.serial_baud == 11);
    CHECK(roster_find(&unit(0)->c.peers, NODE[1]) != NULL); /* from the radio's node list */
    CHECK(unit(0)->radio.overflow == 0 && unit(0)->radio.bad_rx == 0);
}

static bool field(const uint8_t *d, size_t n, uint32_t want, pbf_t *out)
{
    pbr_t r;
    pbf_t f;
    bool hit = false;
    pbr_init(&r, d, n);
    while (pbr_next(&r, &f) > 0)
        if (f.field == want) { *out = f; hit = true; }
    return hit;
}

static bool applied(void)
{
    mtc_apply_t a = unit(0)->c.mt.apply;
    return a != MTC_AP_RUNNING && a != MTC_AP_NONE && ready0();
}

static void configures(void)
{
    unit_reset(2, 0, 0, 2);
    run_until(ready0, 5000);
    unit_t *u = unit(0);
    mtc_t *m = &u->c.mt;
    mb_settings_t s;
    mtc_want_t w;
    mbs_default(&s, "DF63407143733134");
    strcpy(s.nick, "Оленка");
    mbs_key_from_passphrase(&s, "test phrase");
    mbs_want(&s, &w);
    CHECK(mtc_diff(m, &w) == (MTC_D_OWNER | MTC_D_LORA | MTC_D_CHANNEL));
    CHECK(mtc_apply_settings(m, g_now, &w) == MTC_AP_RUNNING);
    CHECK(mtc_send(m, g_now, MTC_BROADCAST, 256, (const uint8_t *)"x", 1, false, false) == 0);
    CHECK(run_until(applied, 60000));
    CHECK(m->apply == MTC_AP_OK);
    CHECK(u->radio.commits == 1 && u->radio.reboots == 1);
    CHECK(m->r.region == 3 && !strcmp(m->r.ch_name, "Meshboy") && m->r.psk_len == 32 &&
          !memcmp(m->r.psk, s.psk, 32) && !strcmp(m->r.long_name, "Оленка"));
    CHECK(u->radio.overflow == 0 && u->radio.bad_rx == 0);
    /* fields this firmware does not know survive */
    pbf_t f;
    CHECK(field(u->radio.lora, u->radio.nlora, 104, &f) && f.v == 1);
    CHECK(field(u->radio.lora, u->radio.nlora, 13, &f) && f.v == 1);
    CHECK(field(u->radio.chan, u->radio.nchan, 7, &f) && f.len == 2);
    CHECK(field(u->radio.dev, u->radio.ndev, 11, &f) && f.len == 28);
    /* second time: nothing to write, no restart */
    CHECK(mtc_apply_settings(m, g_now, &w) == MTC_AP_ALREADY && u->radio.commits == 1);
    /* a role change keeps the rest of the device section */
    w.role = 1;
    mtc_apply_settings(m, g_now, &w);
    CHECK(run_until(applied, 60000) && m->apply == MTC_AP_OK && m->r.role == 1);
    CHECK(field(u->radio.dev, u->radio.ndev, 7, &f) && f.v == 10800);
    /* KEEP leaves the key alone */
    s.key_mode = MBS_KEY_KEEP;
    strcpy(s.ch_name, "Other");
    mbs_want(&s, &w);
    mtc_apply_settings(m, g_now, &w);
    CHECK(run_until(applied, 60000) && m->apply == MTC_AP_OK);
    CHECK(!strcmp(m->r.ch_name, "Other") && m->r.psk_len == 32 && !memcmp(m->r.psk, s.psk, 32));
    /* managed radios are refused, not half-written */
    u->radio.managed = true;
    mtc_start(m, g_now);
    run_until(ready0, 5000);
    strcpy(w.ch_name, "Third");
    CHECK(mtc_apply_settings(m, g_now, &w) == MTC_AP_MANAGED && ready0());
}

static void survives(void)
{
    unit_reset(2, 0, 0, 3);
    run_until(ready0, 5000);
    unit_t *u = unit(0);
    mtc_t *m = &u->c.mt;
    uint32_t syncs = m->syncs;
    run_ms(600000); /* ten quiet minutes: link checks only, no reconnects */
    CHECK(ready0() && m->syncs == syncs && m->lost == 0 && u->radio.admin_rx >= 10);
    CHECK(g_air.sent == 0); /* and nothing on the air */
    fr_power(&u->radio, false);
    run_ms(70000);
    CHECK(!ready0() && m->lost == 1);
    fr_power(&u->radio, true);
    CHECK(run_until(ready0, 10000));
    /* noise and damaged frames between good ones */
    uint32_t rng = 99;
    for (int i = 0; i < 3000; i++) {
        uint8_t junk[40];
        for (int k = 0; k < 40; k++) { rng = rng * 1103515245u + 12345u; junk[k] = (uint8_t)(rng >> 16); }
        if (i % 3 == 0) { junk[0] = 0x94; junk[1] = 0xC3; junk[2] = 0; junk[3] = 36; }
        comm_rx(&u->c, junk, (size_t)(1 + i % 40), g_now);
        if (i % 100 == 0) run_ms(200);
    }
    CHECK(run_until(ready0, 120000));
    run_ms(60000);
    CHECK(ready0());
    /* the wire is cut in the middle of a frame */
    static const uint8_t part[] = {0x94, 0xC3, 0x01, 0x00, 1, 2, 3};
    comm_rx(&u->c, part, sizeof(part), g_now);
    run_ms(120000);
    CHECK(ready0());
    /* the radio restarts on its own */
    syncs = m->syncs;
    u->radio.reboot_at = g_now + 10;
    run_ms(15000);
    CHECK(ready0() && m->syncs == syncs + 1);
}

void suite_link(void);
void suite_link(void)
{
    RUN(connects);
    RUN(configures);
    RUN(survives);
}
