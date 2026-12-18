#pragma once
// Plain interface to the LAN transport. It exposes no Windows or Winsock types so
// story_probe.cpp (which declares its own Win32 imports) can use it safely.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace coop_net_api {

constexpr int kMaxPlayers = 4; // ids 0..3, host = 0

struct PlayerState {
    float x = 0, y = 0, z = 0;
    float heading = 0;
    float vx = 0, vy = 0, vz = 0;
    std::uint8_t health = 100;
    std::uint16_t flags = 0; // bit 0 in vehicle, 1 aiming, 2 firing, 3 sprinting, 4 dead
    std::uint32_t weapon = 0;
    std::uint64_t model = 0;
};

constexpr std::uint16_t kInVehicle = 1, kAiming = 2, kFiring = 4, kSprinting = 8, kDead = 16;
constexpr std::uint64_t kSendIntervalMs = 50;

// Values from coop.ini (net_name, net_code, net_host, net_port). The menu uses them too.
struct Settings {
    std::string name = "Player";
    std::string code;
    std::string host;
    std::uint16_t port = 27960;
};

struct HostEntry {
    std::string name;
    std::string address; // dotted IPv4
    std::uint16_t port = 0;
    int players = 0;
    int maxPlayers = 0;
};

enum class State { Off, Hosting, Connecting, Connected };

class Link {
public:
    Link();
    ~Link();
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    // Reads the net_* keys from coop.ini. Starts the session only when net_mode is host or
    // join. Returns true when a session started; `info` always explains what happened.
    bool Start(const std::string& iniPath, std::string* info);
    // Menu entry points. They use the settings loaded by Start().
    bool StartHost(std::string* info);
    bool StartJoin(const std::string& address, std::uint16_t port, std::string* info);
    void Stop();

    const Settings& settings() const;
    State state() const;
    bool Running() const;
    bool Connected() const;
    bool IsHost() const;
    int LocalId() const;
    int RemoteCount() const;
    std::string JoinedAddress() const; // joiner: host address in use
    std::vector<std::string> LocalAddresses() const; // this PC's LAN IPv4 addresses
    std::vector<std::string> PlayerNames() const;    // remote players currently present

    void Poll(std::uint64_t nowMs);
    void Send(const PlayerState& local);

    // True when remote player `id` has sent at least one state. `out` receives the
    // interpolated state for `nowMs`; `name` receives the player name (17 bytes).
    bool Sample(int id, std::uint64_t nowMs, PlayerState& out, char* name = nullptr) const;
    bool Present(int id) const;

    // Host discovery on the local network (works while the session is off).
    bool ScanStart(std::uint64_t nowMs);
    void ScanPoll(std::uint64_t nowMs);
    bool Scanning() const;
    std::vector<HostEntry> Hosts() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace coop_net_api
