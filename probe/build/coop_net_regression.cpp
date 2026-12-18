// Loopback tests for coop_net.h. No game needed: sockets stay on 127.0.0.1.
#include "../coop_net.h"

#include <cstdio>
#include <filesystem>
#include <vector>

namespace {
int g_failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                \
            ++g_failures;                                                              \
        }                                                                              \
    } while (0)

using namespace coop_net;

State MakeState(float x, float y, float z, float heading = 0, float vx = 0, float vy = 0) {
    State s;
    s.x = x; s.y = y; s.z = z; s.heading = heading; s.vx = vx; s.vy = vy;
    s.health = 80; s.flags = kSprinting; s.weapon = 0xABCD1234u; s.model = 0x1122334455667788ull;
    return s;
}

// Advance the fake clock and let loopback deliver.
void Pump(const std::vector<Session*>& sessions, std::uint64_t& now, int steps) {
    for (int i = 0; i < steps; ++i) {
        now += 10;
        Sleep(1);
        for (auto* s : sessions) s->Poll(now);
    }
}

Config JoinConfig(std::uint16_t port, const char* name, const char* code) {
    Config c;
    c.mode = Mode::Join;
    c.host = "127.0.0.1";
    c.port = port;
    c.name = name;
    c.code = code;
    return c;
}

void TestConfig() {
    const auto path = std::filesystem::temp_directory_path() / "coop_net_test.ini";
    {
        FILE* f = std::fopen(path.string().c_str(), "wb");
        std::fputs("# comment\nclones = 3\nnet_mode = join\nnet_host = 192.0.2.10\nnet_port = 40000\n"
                   "net_name = Tester\nnet_code = demo\n", f);
        std::fclose(f);
    }
    const Config c = LoadConfig(path.string());
    CHECK(c.mode == Mode::Join);
    CHECK(c.host == "192.0.2.10");
    CHECK(c.port == 40000);
    CHECK(c.name == "Tester");
    CHECK(c.code == "demo");
    std::filesystem::remove(path);
    CHECK(LoadConfig("definitely/missing.ini").mode == Mode::Off); // off by default
}

void TestWire() {
    std::uint8_t buf[kMaxPacket];
    Writer w(buf, sizeof(buf));
    WriteState(w, 77, MakeState(1.5f, -2.25f, 30.0f, 1.0f, 3.0f, -4.5f));
    CHECK(w.ok());
    CHECK(w.size() == 39);
    Reader r(buf, w.size());
    std::uint16_t seq = 0;
    State s;
    CHECK(ReadState(r, seq, s));
    CHECK(seq == 77 && s.x == 1.5f && s.y == -2.25f && s.z == 30.0f);
    CHECK(std::fabs(s.vx - 3.0f) < 0.02f && std::fabs(s.vy + 4.5f) < 0.02f);
    CHECK(s.health == 80 && s.flags == kSprinting && s.weapon == 0xABCD1234u && s.model == 0x1122334455667788ull);

    Reader truncated(buf, w.size() - 1);
    CHECK(!ReadState(truncated, seq, s));

    State notANumber = MakeState(0, 0, 0);
    notANumber.x = std::nanf("");
    std::uint8_t b2[kMaxPacket];
    Writer w2(b2, sizeof(b2));
    WriteState(w2, 1, notANumber);
    Reader r2(b2, w2.size());
    CHECK(!ReadState(r2, seq, s)); // NaN rejected

    State offMap = MakeState(0, 0, 0);
    offMap.y = 5.0e6f;
    Writer w3(b2, sizeof(b2));
    WriteState(w3, 1, offMap);
    Reader r3(b2, w3.size());
    CHECK(!ReadState(r3, seq, s)); // absurd coordinate rejected

    CHECK(SeqNewer(2, 1) && !SeqNewer(1, 2) && SeqNewer(0, 65535) && !SeqNewer(5, 5));
}

void TestHardening() {
    // A hostile heading must neither be accepted nor make WrapPi spin.
    for (float huge : {1e30f, -1e30f, 1e9f, 1000.0f}) {
        const float w = WrapPi(huge);
        CHECK(w >= -3.1416f && w <= 3.1416f);
    }
    CHECK(WrapPi(7.0f) > -3.1416f && WrapPi(7.0f) < 3.1416f);
    CHECK(std::fabs(WrapPi(7.0f) - (7.0f - 6.2831853f)) < 1e-3f);
    // Sequence handling: duplicates are stale, a counter restart is not.
    CHECK(SeqStale(10, 10));
    CHECK(SeqStale(9, 10));
    CHECK(!SeqStale(11, 10));
    CHECK(!SeqStale(3, 20000));
    CHECK(!SeqStale(2, 65530)); // wraparound forward
}

void TestTrack() {
    Track t;
    State out;
    CHECK(!t.Sample(1000, out));
    t.Push(1000, MakeState(0, 0, 0, 0));
    t.Push(1100, MakeState(10, 0, 0, 0));
    // now=1150 -> render time 1050: halfway between the two samples.
    CHECK(t.Sample(1150, out));
    CHECK(std::fabs(out.x - 5.0f) < 0.01f);

    // Heading takes the short way around the circle (3.0 -> -3.0 crosses pi, not zero).
    Track h;
    h.Push(1000, MakeState(0, 0, 0, 3.0f));
    h.Push(1100, MakeState(0, 0, 0, -3.0f));
    CHECK(h.Sample(1150, out));
    CHECK(std::fabs(std::fabs(out.heading) - 3.14159f) < 0.01f);

    // Extrapolation uses velocity but stops after kMaxExtrapolateMs.
    Track e;
    e.Push(1000, MakeState(0, 0, 0, 0, 4.0f, 0));
    CHECK(e.Sample(1000 + 100 + 100, out)); // render time is 100 ms past the last sample
    CHECK(std::fabs(out.x - 0.4f) < 0.05f);
    CHECK(e.Sample(1000 + 100 + 5000, out));
    CHECK(std::fabs(out.x - 4.0f * kMaxExtrapolateMs / 1000.0f) < 0.05f);

    // Teleports do not slide across the map.
    Track tp;
    tp.Push(1000, MakeState(0, 0, 0));
    tp.Push(1100, MakeState(500, 0, 0));
    CHECK(tp.Sample(1150, out));
    CHECK(out.x == 0.0f || out.x == 500.0f);

    // Ring buffer keeps only the newest samples and stays ordered.
    Track ring;
    for (int i = 0; i < 20; ++i) ring.Push(1000 + i * 50, MakeState(static_cast<float>(i), 0, 0));
    CHECK(ring.Sample(1000 + 19 * 50 + 100, out));
    CHECK(std::fabs(out.x - 19.0f) < 0.6f);
    ring.Push(10, MakeState(99, 0, 0)); // arrival going backwards is clamped
    CHECK(ring.LastArrival() >= 1000 + 19 * 50);
}

void TestDiscovery() {
    std::uint64_t now = 500000;
    Config hostCfg;
    hostCfg.mode = Mode::Host;
    hostCfg.port = 0;
    hostCfg.name = "Alice";
    hostCfg.code = "lobby";
    Session host;
    std::string error;
    CHECK(host.Start(hostCfg, &error));
    const std::uint16_t port = host.BoundPort();

    // Same room: found, with the host's name and player count.
    Scanner same;
    CHECK(same.Start(port, "lobby", now));
    for (int i = 0; i < 40; ++i) { now += 10; Sleep(1); host.Poll(now); same.Poll(now); }
    CHECK(!same.hosts().empty());
    if (!same.hosts().empty()) {
        CHECK(std::string(same.hosts()[0].name) == "Alice");
        CHECK(same.hosts()[0].players == 1 && same.hosts()[0].maxPlayers == 4);
        CHECK(ntohs(same.hosts()[0].addr.sin_port) == port);
    }

    // Another room code: the host does not answer, so nothing is listed.
    Scanner other;
    CHECK(other.Start(port, "different", now));
    for (int i = 0; i < 40; ++i) { now += 10; Sleep(1); host.Poll(now); other.Poll(now); }
    CHECK(other.hosts().empty());

    // The player count follows joiners.
    Session joiner;
    CHECK(joiner.Start(JoinConfig(port, "Bob", "lobby"), &error));
    for (int i = 0; i < 30; ++i) { now += 10; Sleep(1); host.Poll(now); joiner.Poll(now); }
    CHECK(joiner.connected());
    Scanner again;
    CHECK(again.Start(port, "lobby", now));
    for (int i = 0; i < 40; ++i) { now += 10; Sleep(1); host.Poll(now); joiner.Poll(now); again.Poll(now); }
    CHECK(!again.hosts().empty() && again.hosts()[0].players == 2);

    // A scan ends by itself and keeps its results.
    now += 20000;
    again.Poll(now);
    CHECK(!again.active());
    CHECK(!again.hosts().empty());
}

void TestSession() {
    std::uint64_t now = 100000;
    Config hostCfg;
    hostCfg.mode = Mode::Host;
    hostCfg.port = 0; // any free port
    hostCfg.name = "Host";
    hostCfg.code = "secret";
    Session host;
    std::string error;
    CHECK(host.Start(hostCfg, &error));
    const std::uint16_t port = host.BoundPort();
    CHECK(port != 0);
    CHECK(host.connected() && host.localId() == 0);

    Session a, b;
    CHECK(a.Start(JoinConfig(port, "Alice", "secret"), &error));
    CHECK(b.Start(JoinConfig(port, "Bob", "secret"), &error));
    Pump({&host, &a, &b}, now, 30);
    CHECK(a.connected() && b.connected());
    CHECK(a.localId() >= 1 && b.localId() >= 1 && a.localId() != b.localId());
    CHECK(host.peer(static_cast<std::size_t>(a.localId())) != nullptr);
    CHECK(std::string(host.peer(static_cast<std::size_t>(a.localId()))->name) == "Alice");

    // Wrong code: never connects, and the host counts the drops.
    Session bad;
    CHECK(bad.Start(JoinConfig(port, "Mallory", "wrong"), &error));
    Pump({&host, &a, &b, &bad}, now, 150);
    CHECK(!bad.connected());
    CHECK(host.stats().dropped > 0);

    // Alice moves; Bob and the host both see her, relayed by the host.
    for (int i = 0; i < 12; ++i) {
        a.SendState(MakeState(100.0f + static_cast<float>(i), 200.0f, 30.0f, 0.5f, 1.0f, 0));
        host.SendState(MakeState(-5.0f, -6.0f, 7.0f));
        Pump({&host, &a, &b}, now, 5);
    }
    const Peer* alice = b.peer(static_cast<std::size_t>(a.localId()));
    CHECK(alice != nullptr);
    if (alice) {
        State s;
        CHECK(alice->track.Sample(now, s));
        CHECK(s.x > 99.0f && s.x < 115.0f && std::fabs(s.y - 200.0f) < 0.01f);
        CHECK(s.weapon == 0xABCD1234u);
    }
    const Peer* fromHost = b.peer(0);
    CHECK(fromHost != nullptr);
    const Peer* aliceOnHost = host.peer(static_cast<std::size_t>(a.localId()));
    CHECK(aliceOnHost && !aliceOnHost->track.Empty());
    CHECK(a.peer(static_cast<std::size_t>(a.localId())) == nullptr); // never sees itself

    // Garbage never crashes, and a stranger with the right token cannot inject a player.
    const auto relayedBefore = host.stats().relayed;
    SOCKET raw = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    InetPtonA(AF_INET, "127.0.0.1", &to.sin_addr);
    std::uint32_t lcg = 12345;
    for (int i = 0; i < 300; ++i) {
        std::uint8_t junk[200];
        const int n = 1 + static_cast<int>(lcg % 190);
        for (int j = 0; j < n; ++j) { lcg = lcg * 1664525u + 1013904223u; junk[j] = static_cast<std::uint8_t>(lcg >> 24); }
        ::sendto(raw, reinterpret_cast<const char*>(junk), n, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
    }
    std::uint8_t stranger[kMaxPacket];
    Writer sw(stranger, sizeof(stranger));
    WriteHeader(sw, PacketType::StateUpdate, 1, TokenFromCode("secret"));
    WriteState(sw, 1, MakeState(1, 1, 1));
    ::sendto(raw, reinterpret_cast<const char*>(stranger), static_cast<int>(sw.size()), 0,
             reinterpret_cast<sockaddr*>(&to), sizeof(to));
    closesocket(raw);
    Pump({&host, &a, &b}, now, 30);
    CHECK(host.stats().relayed == relayedBefore);
    CHECK(host.stats().malformed + host.stats().dropped > 0);

    // The host has 3 joiner slots. A 4th joiner gets none.
    Session c, d;
    CHECK(c.Start(JoinConfig(port, "Carol", "secret"), &error));
    CHECK(d.Start(JoinConfig(port, "Dave", "secret"), &error));
    for (int i = 0; i < 8; ++i) { // real clients send 20 Hz, which doubles as the heartbeat
        a.SendState(MakeState(1, 2, 3));
        b.SendState(MakeState(4, 5, 6));
        Pump({&host, &a, &b, &c, &d}, now, 5);
    }
    CHECK(c.connected() != d.connected()); // exactly one of them fit
    CHECK(host.stats().full > 0);
    d.Stop();
    c.Stop();

    // Alice crashes (no goodbye, no more packets). Host and Bob keep playing for 4 s.
    const std::size_t aliceId = static_cast<std::size_t>(a.localId());
    const std::size_t bobId = static_cast<std::size_t>(b.localId());
    for (int i = 0; i < 80; ++i) {
        host.SendState(MakeState(0, 0, 0));
        b.SendState(MakeState(4, 5, 6));
        Pump({&host, &b}, now, 5);
    }
    CHECK(host.peer(aliceId) == nullptr); // dropped after the timeout
    CHECK(b.peer(aliceId) == nullptr);    // and Bob was told
    CHECK(host.peer(bobId) != nullptr);   // Bob is unaffected

    // Bob leaves politely: the goodbye frees his slot immediately.
    b.Stop();
    Pump({&host}, now, 5);
    CHECK(host.peer(bobId) == nullptr);

    // The host stops answering for a while: the joiner times out, then reconnects by itself.
    Session e;
    CHECK(e.Start(JoinConfig(port, "Eve", "secret"), &error));
    Pump({&host, &e}, now, 20);
    CHECK(e.connected());
    Pump({&e}, now, 400); // 4 s with the host not polling
    CHECK(!e.connected());
    Pump({&host, &e}, now, 200);
    CHECK(e.connected());

    // A host that shuts down says goodbye, and joiners drop the session at once.
    host.Stop();
    Pump({&e}, now, 5);
    CHECK(!e.connected());
}
} // namespace

int main() {
    TestConfig();
    TestWire();
    TestHardening();
    TestDiscovery();
    TestTrack();
    TestSession();
    if (g_failures) {
        std::printf("coop_net_regression: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("coop_net_regression: all checks passed\n");
    return 0;
}
