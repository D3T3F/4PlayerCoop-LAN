#pragma once
#ifndef NOMINMAX
#define NOMINMAX // keep std::min/std::max usable after windows.h
#endif
// LAN transport for 4PlayersCoop "networked players" (ghost presence).
//
// UDP star topology: one host relays every player's state to the others, so a
// joiner only needs the host's IPv4 address. Player ids: host = 0, joiners 1..3.
//
// Security model: a shared code is hashed into a 32-bit token that keeps stray
// LAN packets out. There is no encryption or authentication. Use on a trusted LAN.
//
// Everything is driven by a caller supplied millisecond clock so the logic can be
// tested deterministically without the game.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

namespace coop_net {

constexpr std::uint32_t kMagic = 0x54454E43u; // "CNET"
constexpr std::uint8_t kVersion = 1;
constexpr std::size_t kMaxPlayers = 4; // ids 0..3
constexpr std::size_t kMaxPacket = 128;
constexpr std::size_t kNameBytes = 16;
constexpr std::uint64_t kPeerTimeoutMs = 3000;
constexpr std::uint64_t kHelloIntervalMs = 1000;
constexpr std::uint64_t kSendIntervalMs = 50;      // 20 Hz
constexpr std::uint64_t kInterpDelayMs = 100;      // render ghosts this far in the past
constexpr std::uint64_t kMaxExtrapolateMs = 250;
constexpr float kMaxCoord = 100000.0f;
constexpr float kTeleportDistance = 20.0f;
constexpr int kMaxPacketsPerPoll = 64;
constexpr std::uint16_t kDefaultPort = 27960;

enum class Mode { Off, Host, Join };

enum StateFlags : std::uint16_t {
    kInVehicle = 1,
    kAiming = 2,
    kFiring = 4,
    kSprinting = 8,
    kDead = 16,
};

struct State {
    float x = 0, y = 0, z = 0;
    float heading = 0; // radians
    float vx = 0, vy = 0, vz = 0; // m/s
    std::uint8_t health = 100;     // percent
    std::uint16_t flags = 0;
    std::uint32_t weapon = 0;
    std::uint64_t model = 0;
};

struct Config {
    Mode mode = Mode::Off;
    std::string host;               // joiner: dotted IPv4 of the host
    std::uint16_t port = kDefaultPort; // host: listen port (0 = any); joiner: host port
    std::string name = "Player";
    std::string code;               // shared pairing code
};

inline std::string Trim(std::string s) {
    const char* ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return {};
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

// Reads net_* keys from a coop.ini style file. Missing file or keys keep the
// defaults, so LAN stays off unless net_mode is set explicitly.
inline Config LoadConfig(const std::string& path) {
    Config cfg;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key == "net_mode") {
            if (value == "host") cfg.mode = Mode::Host;
            else if (value == "join") cfg.mode = Mode::Join;
            else cfg.mode = Mode::Off;
        } else if (key == "net_host") {
            cfg.host = value;
        } else if (key == "net_port") {
            const long port = std::strtol(value.c_str(), nullptr, 10);
            if (port >= 0 && port <= 65535) cfg.port = static_cast<std::uint16_t>(port);
        } else if (key == "net_name") {
            if (!value.empty()) cfg.name = value.substr(0, kNameBytes - 1);
        } else if (key == "net_code") {
            cfg.code = value;
        }
    }
    return cfg;
}

inline std::uint32_t TokenFromCode(const std::string& code) {
    std::uint32_t h = 2166136261u; // FNV-1a
    for (unsigned char c : code) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

// ---- wire format (little endian, explicit field order, no struct padding) ----
enum class PacketType : std::uint8_t {
    Hello = 1, Welcome = 2, StateUpdate = 3, Bye = 4,
    Discover = 5, // scanner -> broadcast: "who is hosting this room?"
    Announce = 6, // host -> scanner: name[16], players u8, max u8
};

constexpr std::size_t kHeaderBytes = 12; // magic4 version1 type1 player1 pad1 token4

class Writer {
public:
    explicit Writer(std::uint8_t* buffer, std::size_t capacity) : p_(buffer), cap_(capacity) {}
    void U8(std::uint8_t v) { Put(&v, 1); }
    void U16(std::uint16_t v) { Put(&v, 2); }
    void U32(std::uint32_t v) { Put(&v, 4); }
    void U64(std::uint64_t v) { Put(&v, 8); }
    void I16(std::int16_t v) { Put(&v, 2); }
    void F32(float v) { Put(&v, 4); }
    void Bytes(const void* data, std::size_t n) { Put(data, n); }
    std::size_t size() const { return n_; }
    bool ok() const { return ok_; }
private:
    void Put(const void* data, std::size_t n) {
        if (n_ + n > cap_) { ok_ = false; return; }
        std::memcpy(p_ + n_, data, n);
        n_ += n;
    }
    std::uint8_t* p_;
    std::size_t cap_, n_ = 0;
    bool ok_ = true;
};

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : p_(data), size_(size) {}
    std::uint8_t U8() { std::uint8_t v = 0; Get(&v, 1); return v; }
    std::uint16_t U16() { std::uint16_t v = 0; Get(&v, 2); return v; }
    std::uint32_t U32() { std::uint32_t v = 0; Get(&v, 4); return v; }
    std::uint64_t U64() { std::uint64_t v = 0; Get(&v, 8); return v; }
    std::int16_t I16() { std::int16_t v = 0; Get(&v, 2); return v; }
    float F32() { float v = 0; Get(&v, 4); return v; }
    void Bytes(void* out, std::size_t n) { Get(out, n); }
    bool ok() const { return ok_; }
    std::size_t remaining() const { return size_ - pos_; }
private:
    void Get(void* out, std::size_t n) {
        if (pos_ + n > size_) { ok_ = false; std::memset(out, 0, n); return; }
        std::memcpy(out, p_ + pos_, n);
        pos_ += n;
    }
    const std::uint8_t* p_;
    std::size_t size_, pos_ = 0;
    bool ok_ = true;
};

inline void WriteHeader(Writer& w, PacketType type, std::uint8_t player, std::uint32_t token) {
    w.U32(kMagic);
    w.U8(kVersion);
    w.U8(static_cast<std::uint8_t>(type));
    w.U8(player);
    w.U8(0);
    w.U32(token);
}

constexpr float kVelScale = 64.0f; // m/s -> i16 (range about +-511 m/s)

inline void WriteState(Writer& w, std::uint16_t seq, const State& s) {
    const auto vel = [](float v) {
        return static_cast<std::int16_t>(std::clamp(std::lround(v * kVelScale), -32767L, 32767L));
    };
    w.U16(seq);
    w.F32(s.x); w.F32(s.y); w.F32(s.z);
    w.F32(s.heading);
    w.I16(vel(s.vx)); w.I16(vel(s.vy)); w.I16(vel(s.vz));
    w.U8(s.health);
    w.U16(s.flags);
    w.U32(s.weapon);
    w.U64(s.model);
}

inline bool Finite(float v) { return std::isfinite(v) && std::fabs(v) <= kMaxCoord; }

// Returns false for truncated or implausible data (NaN, absurd coordinates).
inline bool ReadState(Reader& r, std::uint16_t& seq, State& s) {
    seq = r.U16();
    s.x = r.F32(); s.y = r.F32(); s.z = r.F32();
    s.heading = r.F32();
    s.vx = r.I16() / kVelScale; s.vy = r.I16() / kVelScale; s.vz = r.I16() / kVelScale;
    s.health = r.U8();
    s.flags = r.U16();
    s.weapon = r.U32();
    s.model = r.U64();
    if (!r.ok()) return false;
    if (!Finite(s.x) || !Finite(s.y) || !Finite(s.z) || !std::isfinite(s.heading) ||
        std::fabs(s.heading) > 100.0f) return false;
    if (s.health > 100) s.health = 100;
    return true;
}

inline bool SeqNewer(std::uint16_t a, std::uint16_t b) { return static_cast<std::int16_t>(a - b) > 0; }

// True when `a` is a stale or duplicate packet. A packet far behind `b` is not stale:
// the sender restarted its counter (new player reusing the slot), so it is accepted.
inline bool SeqStale(std::uint16_t a, std::uint16_t b) {
    const int d = static_cast<std::int16_t>(a - b);
    return d <= 0 && d > -1000;
}

inline float WrapPi(float r) {
    constexpr float kPi = 3.14159265358979f;
    if (!std::isfinite(r)) return 0.0f;
    if (r > kPi || r < -kPi) {
        r = std::fmod(r + kPi, 2 * kPi); // bounded work whatever the input
        if (r < 0) r += 2 * kPi;
        r -= kPi;
    }
    return r;
}

// ---- interpolation ----
class Track {
public:
    void Clear() { count_ = 0; head_ = 0; }
    bool Empty() const { return count_ == 0; }
    std::uint64_t LastArrival() const { return count_ ? At(count_ - 1).at : 0; }

    void Push(std::uint64_t arrivalMs, const State& s) {
        // Arrival times must not go backwards.
        if (count_ && arrivalMs < At(count_ - 1).at) arrivalMs = At(count_ - 1).at;
        if (count_ == kCap) { head_ = (head_ + 1) % kCap; --count_; }
        buf_[(head_ + count_) % kCap] = Entry{arrivalMs, s};
        ++count_;
    }

    // State to render at `nowMs`, delayed by kInterpDelayMs so there are two samples
    // to blend. Extrapolates from the last sample for a short gap, then holds.
    bool Sample(std::uint64_t nowMs, State& out, std::uint64_t delayMs = kInterpDelayMs) const {
        if (!count_) return false;
        const std::uint64_t t = nowMs > delayMs ? nowMs - delayMs : 0;
        const Entry& first = At(0);
        const Entry& last = At(count_ - 1);
        if (t <= first.at) { out = first.s; return true; }
        if (t >= last.at) {
            out = last.s;
            const float dt = static_cast<float>(std::min<std::uint64_t>(t - last.at, kMaxExtrapolateMs)) / 1000.0f;
            out.x += last.s.vx * dt; out.y += last.s.vy * dt; out.z += last.s.vz * dt;
            return true;
        }
        for (std::size_t i = 1; i < count_; ++i) {
            const Entry& a = At(i - 1);
            const Entry& b = At(i);
            if (t > b.at) continue;
            const float span = static_cast<float>(b.at - a.at);
            const float k = span > 0 ? static_cast<float>(t - a.at) / span : 1.0f;
            const float dx = b.s.x - a.s.x, dy = b.s.y - a.s.y, dz = b.s.z - a.s.z;
            if (dx * dx + dy * dy + dz * dz > kTeleportDistance * kTeleportDistance) {
                out = k < 1.0f ? a.s : b.s; // do not slide across a teleport
                return true;
            }
            out = k < 0.5f ? a.s : b.s; // discrete fields
            out.x = a.s.x + dx * k; out.y = a.s.y + dy * k; out.z = a.s.z + dz * k;
            out.heading = WrapPi(a.s.heading + WrapPi(b.s.heading - a.s.heading) * k);
            out.vx = a.s.vx + (b.s.vx - a.s.vx) * k;
            out.vy = a.s.vy + (b.s.vy - a.s.vy) * k;
            out.vz = a.s.vz + (b.s.vz - a.s.vz) * k;
            return true;
        }
        out = last.s;
        return true;
    }

private:
    struct Entry { std::uint64_t at; State s; };
    static constexpr std::size_t kCap = 8;
    const Entry& At(std::size_t i) const { return buf_[(head_ + i) % kCap]; }
    std::array<Entry, kCap> buf_{};
    std::size_t head_ = 0, count_ = 0;
};

struct Peer {
    bool active = false;
    sockaddr_in addr{};              // host side: the joiner's address
    char name[kNameBytes + 1]{};
    std::uint64_t lastRecvMs = 0;
    std::uint16_t lastSeq = 0;
    bool haveSeq = false;
    Track track;
};

struct Stats {
    std::uint32_t received = 0, dropped = 0, relayed = 0, full = 0, malformed = 0;
};

class Session {
public:
    ~Session() { Stop(); }

    bool Start(const Config& cfg, std::string* error = nullptr) {
        Stop();
        if (cfg.mode == Mode::Off) return Fail(error, "net_mode is off");
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return Fail(error, "WSAStartup failed");
        wsaUp_ = true;
        socket_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socket_ == INVALID_SOCKET) { Stop(); return Fail(error, "socket() failed"); }
        u_long nonBlocking = 1;
        ioctlsocket(socket_, FIONBIO, &nonBlocking);
        // Ignore ICMP "port unreachable" surfacing as recvfrom errors on UDP.
        BOOL noReset = FALSE;
        DWORD bytes = 0;
        WSAIoctl(socket_, SIO_UDP_CONNRESET, &noReset, sizeof(noReset), nullptr, 0, &bytes, nullptr, nullptr);

        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_ANY);
        local.sin_port = htons(cfg.mode == Mode::Host ? cfg.port : 0);
        if (::bind(socket_, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
            Stop();
            return Fail(error, "bind() failed (port in use?)");
        }
        if (cfg.mode == Mode::Join) {
            hostAddr_ = {};
            hostAddr_.sin_family = AF_INET;
            hostAddr_.sin_port = htons(cfg.port);
            if (InetPtonA(AF_INET, cfg.host.c_str(), &hostAddr_.sin_addr) != 1) {
                Stop();
                return Fail(error, "net_host must be a dotted IPv4 address");
            }
        }
        cfg_ = cfg;
        token_ = TokenFromCode(cfg.code);
        localId_ = cfg.mode == Mode::Host ? 0 : -1;
        connected_ = cfg.mode == Mode::Host;
        lastHelloMs_ = 0;
        lastHostRecvMs_ = 0;
        seq_ = 0;
        stats_ = {};
        for (auto& p : peers_) p = Peer{};
        return true;
    }

    void Stop() {
        if (socket_ != INVALID_SOCKET) {
            if (cfg_.mode == Mode::Host) {
                for (std::size_t i = 1; i < kMaxPlayers; ++i)
                    if (peers_[i].active) SendBye(peers_[i].addr, 0);
            } else if (cfg_.mode == Mode::Join && connected_) {
                SendBye(hostAddr_, static_cast<std::uint8_t>(localId_));
            }
            closesocket(socket_);
            socket_ = INVALID_SOCKET;
        }
        if (wsaUp_) { WSACleanup(); wsaUp_ = false; }
        cfg_.mode = Mode::Off;
        connected_ = false;
        localId_ = -1;
        for (auto& p : peers_) p = Peer{}; // no stale players after a stop
    }

    bool running() const { return socket_ != INVALID_SOCKET; }
    Mode mode() const { return cfg_.mode; }
    bool connected() const { return running() && connected_; }
    int localId() const { return localId_; }
    const Stats& stats() const { return stats_; }

    std::uint16_t BoundPort() const {
        sockaddr_in a{};
        int len = sizeof(a);
        if (socket_ == INVALID_SOCKET || getsockname(socket_, reinterpret_cast<sockaddr*>(&a), &len) != 0) return 0;
        return ntohs(a.sin_port);
    }

    // Remote players only (never the local id). Null when the slot is empty.
    const Peer* peer(std::size_t id) const {
        if (id >= kMaxPlayers || static_cast<int>(id) == localId_ || !peers_[id].active) return nullptr;
        return &peers_[id];
    }

    // Receive, expire silent peers, and keep the handshake alive.
    void Poll(std::uint64_t nowMs) {
        if (!running()) return;
        for (int i = 0; i < kMaxPacketsPerPoll; ++i) {
            std::uint8_t buf[kMaxPacket + 1];
            sockaddr_in from{};
            int fromLen = sizeof(from);
            const int n = ::recvfrom(socket_, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                     reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (n == SOCKET_ERROR) {
                if (WSAGetLastError() == WSAEWOULDBLOCK) break; // queue is empty
                // An oversized datagram (WSAEMSGSIZE) or a transient error is already consumed.
                // Count it and keep draining, otherwise one bad packet per poll would starve real ones.
                ++stats_.malformed;
                continue;
            }
            if (n == 0) { ++stats_.malformed; continue; }
            Handle(buf, static_cast<std::size_t>(n), from, nowMs);
        }
        if (cfg_.mode == Mode::Host) {
            for (std::size_t i = 1; i < kMaxPlayers; ++i) {
                if (peers_[i].active && nowMs - peers_[i].lastRecvMs > kPeerTimeoutMs) DropJoiner(i);
            }
        } else if (cfg_.mode == Mode::Join) {
            if (connected_ && nowMs - lastHostRecvMs_ > kPeerTimeoutMs) {
                connected_ = false;
                localId_ = -1;
                for (auto& p : peers_) p = Peer{};
            } else if (connected_) {
                // A lost Bye must not leave a departed player's stand-in behind.
                for (auto& p : peers_) {
                    if (p.active && nowMs - p.lastRecvMs > kPeerTimeoutMs) p = Peer{};
                }
            }
            if (!connected_ && nowMs - lastHelloMs_ >= kHelloIntervalMs) {
                lastHelloMs_ = nowMs;
                SendHello();
            }
        }
    }

    // Broadcast the local player's state. The caller decides the cadence (kSendIntervalMs).
    void SendState(const State& s) {
        if (!connected()) return;
        std::uint8_t buf[kMaxPacket];
        Writer w(buf, sizeof(buf));
        WriteHeader(w, PacketType::StateUpdate, static_cast<std::uint8_t>(localId_), token_);
        WriteState(w, ++seq_, s);
        if (cfg_.mode == Mode::Join) {
            SendTo(hostAddr_, buf, w.size());
        } else {
            for (std::size_t i = 1; i < kMaxPlayers; ++i)
                if (peers_[i].active) SendTo(peers_[i].addr, buf, w.size());
        }
    }

private:
    static bool Fail(std::string* error, const char* message) {
        if (error) *error = message;
        return false;
    }

    static bool SameAddr(const sockaddr_in& a, const sockaddr_in& b) {
        return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
    }

    void SendTo(const sockaddr_in& to, const std::uint8_t* data, std::size_t n) {
        ::sendto(socket_, reinterpret_cast<const char*>(data), static_cast<int>(n), 0,
                 reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    }

    void SendHello() {
        std::uint8_t buf[kMaxPacket];
        Writer w(buf, sizeof(buf));
        WriteHeader(w, PacketType::Hello, 0, token_);
        char name[kNameBytes]{};
        std::memcpy(name, cfg_.name.c_str(), std::min(cfg_.name.size(), kNameBytes - 1));
        w.Bytes(name, kNameBytes);
        SendTo(hostAddr_, buf, w.size());
    }

    void SendWelcome(const sockaddr_in& to, std::uint8_t id) {
        std::uint8_t buf[kMaxPacket];
        Writer w(buf, sizeof(buf));
        WriteHeader(w, PacketType::Welcome, id, token_);
        SendTo(to, buf, w.size());
    }

    void SendBye(const sockaddr_in& to, std::uint8_t id) {
        std::uint8_t buf[kMaxPacket];
        Writer w(buf, sizeof(buf));
        WriteHeader(w, PacketType::Bye, id, token_);
        SendTo(to, buf, w.size());
    }

    void SendAnnounce(const sockaddr_in& to) {
        std::uint8_t buf[kMaxPacket];
        Writer w(buf, sizeof(buf));
        WriteHeader(w, PacketType::Announce, 0, token_);
        char name[kNameBytes]{};
        std::memcpy(name, cfg_.name.c_str(), std::min(cfg_.name.size(), kNameBytes - 1));
        w.Bytes(name, kNameBytes);
        std::uint8_t players = 1;
        for (std::size_t i = 1; i < kMaxPlayers; ++i) players = static_cast<std::uint8_t>(players + (peers_[i].active ? 1 : 0));
        w.U8(players);
        w.U8(static_cast<std::uint8_t>(kMaxPlayers));
        SendTo(to, buf, w.size());
    }

    void DropJoiner(std::size_t id) {
        peers_[id] = Peer{};
        for (std::size_t i = 1; i < kMaxPlayers; ++i)
            if (peers_[i].active) SendBye(peers_[i].addr, static_cast<std::uint8_t>(id));
    }

    void Handle(const std::uint8_t* data, std::size_t size, const sockaddr_in& from, std::uint64_t nowMs) {
        if (size > kMaxPacket || size < kHeaderBytes) { ++stats_.malformed; return; }
        Reader r(data, size);
        if (r.U32() != kMagic || r.U8() != kVersion) { ++stats_.dropped; return; }
        const auto type = static_cast<PacketType>(r.U8());
        const std::uint8_t player = r.U8();
        r.U8();
        if (r.U32() != token_) { ++stats_.dropped; return; }
        if (player >= kMaxPlayers) { ++stats_.malformed; return; }
        ++stats_.received;
        if (cfg_.mode == Mode::Host) HandleAsHost(type, player, r, data, size, from, nowMs);
        else HandleAsJoiner(type, player, r, from, nowMs);
    }

    void HandleAsHost(PacketType type, std::uint8_t player, Reader& r, const std::uint8_t* data, std::size_t size,
                      const sockaddr_in& from, std::uint64_t nowMs) {
        // The reply is 30 bytes for a 12 byte request (2.5x), so it cannot be used as a big amplifier.
        if (type == PacketType::Discover) { SendAnnounce(from); return; }
        // Find the joiner by source address; ids are never trusted from the packet alone.
        int id = -1;
        for (std::size_t i = 1; i < kMaxPlayers; ++i)
            if (peers_[i].active && SameAddr(peers_[i].addr, from)) { id = static_cast<int>(i); break; }

        if (type == PacketType::Hello) {
            char helloName[kNameBytes + 1]{};
            r.Bytes(helloName, kNameBytes);
            if (!r.ok()) { ++stats_.malformed; return; } // never take a slot for a truncated Hello
            if (id < 0) {
                for (std::size_t i = 1; i < kMaxPlayers; ++i)
                    if (!peers_[i].active) { id = static_cast<int>(i); break; }
                if (id < 0) { ++stats_.full; return; }
                peers_[id] = Peer{};
                peers_[id].active = true;
                peers_[id].addr = from;
            }
            std::memcpy(peers_[id].name, helloName, sizeof(helloName));
            peers_[id].name[kNameBytes] = '\0';
            for (std::size_t i = 0; i < kNameBytes; ++i) {
                const unsigned char c = static_cast<unsigned char>(peers_[id].name[i]);
                if (c != 0 && (c < 32 || c > 126 || c == '~')) peers_[id].name[i] = '?'; // printable, no UI markup
            }
            peers_[id].lastRecvMs = nowMs;
            SendWelcome(from, static_cast<std::uint8_t>(id));
            return;
        }
        if (id < 0 || player != id) { ++stats_.dropped; return; }
        peers_[id].lastRecvMs = nowMs;
        if (type == PacketType::Bye) { DropJoiner(static_cast<std::size_t>(id)); return; }
        if (type != PacketType::StateUpdate) return;

        std::uint16_t seq = 0;
        State s;
        if (!ReadState(r, seq, s)) { ++stats_.malformed; return; }
        if (peers_[id].haveSeq && SeqStale(seq, peers_[id].lastSeq)) return; // old or duplicate
        peers_[id].haveSeq = true;
        peers_[id].lastSeq = seq;
        peers_[id].track.Push(nowMs, s);
        for (std::size_t i = 1; i < kMaxPlayers; ++i) {
            if (peers_[i].active && static_cast<int>(i) != id) {
                SendTo(peers_[i].addr, data, size); // verbatim relay, player id already set
                ++stats_.relayed;
            }
        }
    }

    void HandleAsJoiner(PacketType type, std::uint8_t player, Reader& r, const sockaddr_in& from, std::uint64_t nowMs) {
        if (!SameAddr(from, hostAddr_)) { ++stats_.dropped; return; }
        if (type == PacketType::Bye && player == 0) {
            // The host is shutting down: forget the session and go back to retrying the handshake.
            connected_ = false;
            localId_ = -1;
            for (auto& p : peers_) p = Peer{};
            return;
        }
        lastHostRecvMs_ = nowMs;
        if (type == PacketType::Welcome) {
            if (player == 0) { ++stats_.malformed; return; }
            localId_ = player;
            connected_ = true;
            return;
        }
        if (!connected_ || player == localId_) return;
        if (type == PacketType::Bye) { peers_[player] = Peer{}; return; }
        if (type != PacketType::StateUpdate) return;
        std::uint16_t seq = 0;
        State s;
        if (!ReadState(r, seq, s)) { ++stats_.malformed; return; }
        Peer& p = peers_[player];
        if (!p.active) { p = Peer{}; p.active = true; std::snprintf(p.name, sizeof(p.name), "Player %u", player); }
        if (p.haveSeq && SeqStale(seq, p.lastSeq)) return;
        p.haveSeq = true;
        p.lastSeq = seq;
        p.lastRecvMs = nowMs;
        p.track.Push(nowMs, s);
    }

    Config cfg_;
    SOCKET socket_ = INVALID_SOCKET;
    bool wsaUp_ = false;
    bool connected_ = false;
    int localId_ = -1;
    std::uint32_t token_ = 0;
    std::uint16_t seq_ = 0;
    sockaddr_in hostAddr_{};
    std::uint64_t lastHelloMs_ = 0, lastHostRecvMs_ = 0;
    std::array<Peer, kMaxPlayers> peers_{};
    Stats stats_{};
};

// ---- host discovery ----
struct HostInfo {
    char name[kNameBytes + 1]{};
    sockaddr_in addr{};      // where to join (the host's address and port)
    std::uint8_t players = 0, maxPlayers = 0;
    std::uint64_t lastSeenMs = 0;
};

inline std::string AddrToString(const sockaddr_in& a) {
    char ip[INET_ADDRSTRLEN]{};
    InetNtopA(AF_INET, const_cast<IN_ADDR*>(&a.sin_addr), ip, sizeof(ip));
    return ip;
}

// Up, non-loopback IPv4 interfaces of this PC. Used to build directed broadcasts and to
// tell the user which address to give friends. Needs WSAStartup to have run.
struct LocalInterface { sockaddr_in addr{}; sockaddr_in broadcast{}; };
inline std::vector<LocalInterface> LocalInterfaces() {
    std::vector<LocalInterface> out;
    SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return out;
    // Machines with Hyper-V, WSL, VPNs or Docker can have many adapters: grow the buffer on WSAEFAULT.
    std::vector<INTERFACE_INFO> info(16);
    DWORD bytes = 0;
    int rc = -1;
    for (int attempt = 0; attempt < 4; ++attempt) {
        rc = WSAIoctl(s, SIO_GET_INTERFACE_LIST, nullptr, 0, info.data(),
                      static_cast<DWORD>(info.size() * sizeof(INTERFACE_INFO)), &bytes, nullptr, nullptr);
        if (rc == 0 || WSAGetLastError() != WSAEFAULT) break;
        info.resize(info.size() * 4);
    }
    if (rc == 0) {
        const std::size_t count = std::min<std::size_t>(bytes / sizeof(INTERFACE_INFO), info.size());
        for (std::size_t i = 0; i < count; ++i) {
            const auto& it = info[i];
            if (!(it.iiFlags & IFF_UP) || (it.iiFlags & IFF_LOOPBACK) || it.iiAddress.Address.sa_family != AF_INET) continue;
            LocalInterface li;
            li.addr = it.iiAddress.AddressIn;
            li.broadcast = li.addr;
            li.broadcast.sin_addr.s_addr = it.iiAddress.AddressIn.sin_addr.s_addr |
                                           ~it.iiNetmask.AddressIn.sin_addr.s_addr;
            out.push_back(li);
        }
    }
    closesocket(s);
    return out;
}

// Finds hosts of the same room on the local network. Independent of Session so it can run
// while LAN is off. Call Start, then Poll every tick; Hosts() lists answers seen recently.
class Scanner {
public:
    ~Scanner() { Stop(); }

    bool Start(std::uint16_t port, const std::string& code, std::uint64_t nowMs, std::uint64_t durationMs = 8000) {
        Stop();
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
        wsaUp_ = true;
        socket_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socket_ == INVALID_SOCKET) { Stop(); return false; }
        u_long nonBlocking = 1;
        ioctlsocket(socket_, FIONBIO, &nonBlocking);
        BOOL yes = TRUE;
        setsockopt(socket_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof(yes));
        BOOL noReset = FALSE;
        DWORD bytes = 0;
        WSAIoctl(socket_, SIO_UDP_CONNRESET, &noReset, sizeof(noReset), nullptr, 0, &bytes, nullptr, nullptr);
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_ANY);
        if (::bind(socket_, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) { Stop(); return false; }
        port_ = port;
        token_ = TokenFromCode(code);
        endMs_ = nowMs + durationMs;
        nextSendMs_ = nowMs;
        hosts_.clear();
        targets_.clear();
        const auto add = [&](std::uint32_t addrNetOrder) {
            sockaddr_in a{};
            a.sin_family = AF_INET;
            a.sin_port = htons(port);
            a.sin_addr.s_addr = addrNetOrder;
            for (const auto& t : targets_) if (t.sin_addr.s_addr == a.sin_addr.s_addr) return;
            targets_.push_back(a);
        };
        add(htonl(INADDR_BROADCAST));
        add(htonl(INADDR_LOOPBACK)); // a host on this same PC
        for (const auto& li : LocalInterfaces()) add(li.broadcast.sin_addr.s_addr);
        return true;
    }

    void Stop() {
        if (socket_ != INVALID_SOCKET) { closesocket(socket_); socket_ = INVALID_SOCKET; }
        if (wsaUp_) { WSACleanup(); wsaUp_ = false; }
    }

    bool active() const { return socket_ != INVALID_SOCKET; }
    const std::vector<HostInfo>& hosts() const { return hosts_; }
    void Reset() { Stop(); hosts_.clear(); }

    void Poll(std::uint64_t nowMs) {
        if (!active()) return;
        if (nowMs >= endMs_) { Stop(); return; } // results stay visible after the scan ends
        // Hosts that stopped answering (closed the game) leave the list while the scan runs.
        hosts_.erase(std::remove_if(hosts_.begin(), hosts_.end(),
                                    [nowMs](const HostInfo& h) { return nowMs - h.lastSeenMs > 4000; }),
                     hosts_.end());
        if (nowMs >= nextSendMs_) {
            nextSendMs_ = nowMs + 1000;
            std::uint8_t buf[kHeaderBytes];
            Writer w(buf, sizeof(buf));
            WriteHeader(w, PacketType::Discover, 0, token_);
            for (const auto& t : targets_)
                ::sendto(socket_, reinterpret_cast<const char*>(buf), static_cast<int>(w.size()), 0,
                         reinterpret_cast<const sockaddr*>(&t), sizeof(t));
        }
        for (int i = 0; i < kMaxPacketsPerPoll; ++i) {
            std::uint8_t buf[kMaxPacket + 1];
            sockaddr_in from{};
            int fromLen = sizeof(from);
            const int n = ::recvfrom(socket_, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                     reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (n == SOCKET_ERROR) {
                if (WSAGetLastError() == WSAEWOULDBLOCK) break;
                continue;
            }
            if (n < static_cast<int>(kHeaderBytes) || n > static_cast<int>(kMaxPacket)) continue;
            Reader r(buf, static_cast<std::size_t>(n));
            if (r.U32() != kMagic || r.U8() != kVersion) continue;
            if (static_cast<PacketType>(r.U8()) != PacketType::Announce) continue;
            r.U8(); r.U8();
            if (r.U32() != token_) continue;
            HostInfo h;
            r.Bytes(h.name, kNameBytes);
            h.players = r.U8();
            h.maxPlayers = r.U8();
            if (!r.ok()) continue;
            h.name[kNameBytes] = '\0';
            for (std::size_t k = 0; k < kNameBytes; ++k) {
                const unsigned char c = static_cast<unsigned char>(h.name[k]);
                if (c != 0 && (c < 32 || c > 126 || c == '~')) h.name[k] = '?';
            }
            h.addr = from;
            h.lastSeenMs = nowMs;
            Remember(h);
        }
    }

private:
    void Remember(const HostInfo& h) {
        // One entry per IP: a spoofing peer cannot fill the list with ports of the same address.
        for (auto& e : hosts_) {
            if (e.addr.sin_addr.s_addr == h.addr.sin_addr.s_addr) { e = h; return; }
        }
        if (hosts_.size() < 8) hosts_.push_back(h); // a LAN has a handful of rooms; cap hostile floods
    }

    SOCKET socket_ = INVALID_SOCKET;
    bool wsaUp_ = false;
    std::uint16_t port_ = kDefaultPort;
    std::uint32_t token_ = 0;
    std::uint64_t endMs_ = 0, nextSendMs_ = 0;
    std::vector<sockaddr_in> targets_;
    std::vector<HostInfo> hosts_;
};

} // namespace coop_net
