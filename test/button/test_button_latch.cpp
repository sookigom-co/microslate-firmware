// Host tests for the button latch: presses made while the main loop is blocked drawing reach it afterwards.
// Run with: sh test/run-host-tests.sh
#include "button_latch.h"

#include <cstdio>
#include <vector>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

constexpr uint8_t BACK = 0, CONFIRM = 1, LEFT = 2, RIGHT = 3, UP = 4, DOWN = 5, POWER = 6;
constexpr uint8_t bit(uint8_t b) { return static_cast<uint8_t>(1u << b); }

struct Press {
  uint8_t button;
  uint32_t downMs, upMs;
};

static uint8_t rawAt(const std::vector<Press>& presses, uint32_t t) {
  uint8_t m = 0;
  for (const auto& p : presses) {
    if (t >= p.downMs && t < p.upMs) m |= bit(p.button);
  }
  return m;
}

struct Played {
  uint8_t button;
  uint32_t pressMs, releaseMs;
};

static void track(std::vector<Played>& out, uint8_t last, uint8_t now, uint32_t t) {
  for (uint8_t b = 0; b < 8; ++b) {
    if ((now & bit(b)) && !(last & bit(b))) out.push_back({b, t, 0});
    if (!(now & bit(b)) && (last & bit(b))) {
      for (auto& p : out) {
        if (p.button == b && p.releaseMs == 0) p.releaseMs = t;
      }
    }
  }
}

// The X4 main loop: a pass every 10 ms, and a screen update after every press edge (and release edge with
// stallOnRelease) while the timer reads the buttons every 10 ms. Without the latch: InputManager's 5 ms debounce.
struct LoopSim {
  bool useLatch = true;
  bool stallOnRelease = false;
  uint32_t samplePhase = 0;
  uint32_t stallMs = 900;
  ButtonLatch latch;
  uint8_t debounced = 0, lastRaw = 0, lastHeld = 0;
  uint32_t lastChange = 0;
  std::vector<Played> edges;

  void run(const std::vector<Press>& presses, uint32_t until) {
    for (uint32_t t = 0; t < until;) {
      const uint8_t raw = rawAt(presses, t);
      uint8_t held;
      if (useLatch) {
        latch.sample(raw, t, false);
        held = latch.replay(t);
      } else {
        if (raw != lastRaw) {
          lastRaw = raw;
          lastChange = t;
        }
        if (t - lastChange > 5) debounced = raw;
        held = debounced;
      }
      const bool pressed = held & ~lastHeld;
      const bool let = lastHeld & ~held;
      track(edges, lastHeld, held, t);
      lastHeld = held;
      if (pressed || (stallOnRelease && let)) {
        if (useLatch) {
          for (uint32_t s = t + samplePhase; s < t + stallMs; s += 10) latch.sample(rawAt(presses, s), s, true);
        }
        t += stallMs;
      } else {
        t += 10;
      }
    }
  }
  size_t count(uint8_t b) const {
    size_t n = 0;
    for (const auto& e : edges) n += e.button == b;
    return n;
  }
  const Played* nth(uint8_t b, size_t n) const {
    for (const auto& e : edges) {
      if (e.button == b && n-- == 0) return &e;
    }
    return nullptr;
  }
};

static void testTapDuringStall() {
  // Down pressed, which redraws; a second 100 ms Down press inside that 0.9 s update.
  const std::vector<Press> presses = {{DOWN, 100, 200}, {DOWN, 400, 500}};
  LoopSim before;
  before.useLatch = false;
  before.run(presses, 3000);
  CHECK(before.count(DOWN) == 1);   // the second press is lost without the latch
  LoopSim after;
  after.run(presses, 3000);
  CHECK(after.count(DOWN) == 2);
  CHECK(after.latch.latched() == 1);
  const Played* p = after.nth(DOWN, 1);
  CHECK(p && p->releaseMs - p->pressMs >= 100);   // held at least its own length
}

static void testShortestPress() {
  for (uint32_t phase = 0; phase < 10; ++phase) {
    LoopSim sim;
    sim.samplePhase = phase;
    sim.run({{CONFIRM, 100, 200}, {DOWN, 401, 451}}, 3000);   // 50 ms, every sampling phase
    CHECK(sim.count(DOWN) == 1);
  }
}

static void testGlitchIgnored() {
  ButtonLatch l;
  for (uint32_t t = 0; t < 900; t += 10) l.sample(t == 300 ? bit(RIGHT) : 0, t, true);   // one stray reading
  CHECK(l.latched() == 0);
  CHECK(l.replay(900) == 0);
}

static void testHoldsKeepTheirLength() {
  LoopSim confirm;   // 0.85 s inside an update: past the 0.8 s notes-list hold
  confirm.run({{DOWN, 0, 40}, {CONFIRM, 60, 910}}, 4000);
  const Played* c = confirm.nth(CONFIRM, 0);
  CHECK(confirm.count(CONFIRM) == 1 && c && c->releaseMs - c->pressMs >= 800);

  LoopSim power;   // a short power press inside an update: 50-1000 ms opens the main menu
  power.run({{DOWN, 0, 40}, {POWER, 300, 400}}, 4000);
  const Played* p = power.nth(POWER, 0);
  CHECK(power.count(POWER) == 1 && p && p->releaseMs - p->pressMs > 50 && p->releaseMs - p->pressMs < 1000);

  LoopSim hold;   // Power held 3.5 s while Down makes an update: one press, held throughout
  hold.run({{POWER, 0, 3500}, {DOWN, 50, 120}}, 6000);
  const Played* h = hold.nth(POWER, 0);
  CHECK(hold.count(POWER) == 1 && h && h->releaseMs >= 3500 && h->releaseMs - h->pressMs >= 3000);
  CHECK(hold.count(DOWN) == 1);
}

// Presses read while blocked, then played back on 10 ms passes that do not redraw (Power, a held Confirm).
static Played playedAlone(uint8_t button, uint32_t len) {
  ButtonLatch l;
  for (uint32_t t = 0; t < 1000; t += 10) l.sample(t >= 100 && t < 100 + len ? bit(button) : 0, t, true);
  std::vector<Played> played;
  uint8_t last = 0;
  for (uint32_t t = 1000; t < 3000; t += 10) {
    const uint8_t now = l.replay(t);
    track(played, last, now, t);
    last = now;
  }
  return played.size() == 1 ? played[0] : Played{0xFF, 0, 0};
}

static void testReplayLength() {
  const Played power = playedAlone(POWER, 100);
  CHECK(power.button == POWER && power.releaseMs - power.pressMs >= 100 && power.releaseMs - power.pressMs <= 110);
  const Played confirm = playedAlone(CONFIRM, 850);
  CHECK(confirm.button == CONFIRM && confirm.releaseMs - confirm.pressMs >= 850);
}

static void testQueueFull() {
  ButtonLatch l;
  uint32_t t = 0;
  for (int i = 0; i < 12; ++i) {   // 12 presses while blocked: 15 slots hold 7 presses and their releases
    for (int k = 0; k < 3; ++k, t += 10) l.sample(bit(DOWN), t, true);
    for (int k = 0; k < 3; ++k, t += 10) l.sample(0, t, true);
  }
  CHECK(l.latched() == 7);
  CHECK(l.lost() == 5);
  std::vector<Played> played;
  uint8_t last = 0;
  for (int pass = 0; pass < 100; ++pass, t += 10) {
    const uint8_t now = l.replay(t);
    track(played, last, now, t);
    last = now;
  }
  CHECK(played.size() == 7 && last == 0);
}

// Two presses; the second starts anywhere from inside the update the first caused to well after it.
static int sweep(uint8_t firstButton, uint8_t secondButton, uint32_t secondLen, bool stallOnRelease) {
  int wrong = 0;
  for (uint32_t phase = 0; phase < 10; phase += 3) {
    for (uint32_t start = 230; start < 1700; start += 7) {
      LoopSim sim;
      sim.samplePhase = phase;
      sim.stallOnRelease = stallOnRelease;
      sim.run({{firstButton, 100, 200}, {secondButton, start, start + secondLen}}, 6000);
      const size_t want = firstButton == secondButton ? 2 : 1;
      if (sim.count(secondButton) != want || sim.count(firstButton) != want) {
        if (++wrong <= 3) printf("  sweep %u->%u start=%u phase=%u: %zu\n", firstButton, secondButton, start, phase,
                                 sim.count(secondButton));
      }
    }
  }
  return wrong;
}

static void testSweeps() {
  CHECK(sweep(DOWN, DOWN, 100, false) == 0);       // the same button twice
  CHECK(sweep(CONFIRM, DOWN, 100, false) == 0);    // a press still down when the update ends
  CHECK(sweep(CONFIRM, CONFIRM, 60, true) == 0);   // Confirm on release in the notes list redraws on the release
}

static void testRandomSequences() {
  // One button at a time, 50-400 ms presses 30-1200 ms apart; every press reaches the loop exactly once, in order.
  uint32_t seed = 851;
  const auto rnd = [&seed](uint32_t n) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 8) % n;
  };
  const uint8_t buttons[] = {BACK, CONFIRM, LEFT, RIGHT, UP, DOWN};
  int wrong = 0;
  for (int run = 0; run < 3000; ++run) {
    std::vector<Press> presses;
    uint32_t t = 100;
    const int n = 2 + static_cast<int>(rnd(6));
    for (int i = 0; i < n; ++i) {
      const uint32_t len = 50 + rnd(350);
      presses.push_back({buttons[rnd(6)], t, t + len});
      t += len + 30 + rnd(1170);
    }
    LoopSim sim;
    sim.samplePhase = rnd(10);
    sim.stallOnRelease = rnd(2) != 0;
    sim.stallMs = 300 + rnd(700);
    sim.run(presses, t + 2000 * static_cast<uint32_t>(n) + 3000);
    bool ok = sim.edges.size() == presses.size();
    for (size_t i = 0; ok && i < presses.size(); ++i) ok = sim.edges[i].button == presses[i].button;
    if (!ok && ++wrong <= 3) printf("  random run=%d: %zu played of %zu\n", run, sim.edges.size(), presses.size());
  }
  CHECK(wrong == 0);
}

int main() {
  testTapDuringStall();
  testShortestPress();
  testGlitchIgnored();
  testHoldsKeepTheirLength();
  testReplayLength();
  testQueueFull();
  testSweeps();
  testRandomSequences();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
