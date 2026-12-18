#include "coop_net_api.h"
#include "coop_net.h"

#include <cstdio>

namespace coop_net_api {

namespace {
coop_net::State ToWire(const PlayerState& s) {
    coop_net::State w;
    w.x = s.x; w.y = s.y; w.z = s.z; w.heading = s.heading;
    w.vx = s.vx; w.vy = s.vy; w.vz = s.vz;
    w.health = s.health; w.flags = s.flags; w.weapon = s.weapon; w.model = s.model;
    return w;
}

PlayerState FromWire(const coop_net::State& w) {
    PlayerState s;
    s.x = w.x; s.y = w.y; s.z = w.z; s.heading = w.heading;
    s.vx = w.vx; s.vy = w.vy; s.vz = w.vz;
    s.health = w.health; s.flags = w.flags; s.weapon = w.weapon; s.model = w.model;
    return s;
}
} // namespace

struct Link::Impl {
    coop_net::Session session;
    coop_net::Scanner scanner;
    Settings settings;
    std::string joinedAddress;
};

Link::Link() : impl_(std::make_unique<Impl>()) {}
Link::~Link() = default;

bool Link::Start(const std::string& iniPath, std::string* info) {
    const coop_net::Config cfg = coop_net::LoadConfig(iniPath);
    impl_->settings.name = cfg.name;
    impl_->settings.code = cfg.code;
    impl_->settings.host = cfg.host;
    impl_->settings.port = cfg.port ? cfg.port : coop_net::kDefaultPort;
    if (cfg.mode == coop_net::Mode::Host) return StartHost(info);
    if (cfg.mode == coop_net::Mode::Join) return StartJoin(cfg.host, cfg.port, info);
    if (info) *info = "LAN is off (use the LAN page of the F8 menu, or set net_mode in coop.ini)";
    return false;
}

bool Link::StartHost(std::string* info) {
    coop_net::Config cfg;
    cfg.mode = coop_net::Mode::Host;
    cfg.port = impl_->settings.port;
    cfg.name = impl_->settings.name;
    cfg.code = impl_->settings.code;
    impl_->scanner.Reset(); // a finished search must not list our own game
    std::string error;
    if (!impl_->session.Start(cfg, &error)) {
        if (info) *info = "LAN failed to start: " + error;
        return false;
    }
    impl_->joinedAddress.clear();
    if (info) {
        char line[96];
        std::snprintf(line, sizeof(line), "LAN host listening on UDP port %u", impl_->session.BoundPort());
        *info = line;
        if (cfg.code.empty()) *info += " (WARNING: net_code is empty, anyone on the LAN can join)";
    }
    return true;
}

bool Link::StartJoin(const std::string& address, std::uint16_t port, std::string* info) {
    coop_net::Config cfg;
    cfg.mode = coop_net::Mode::Join;
    cfg.host = address;
    cfg.port = port ? port : impl_->settings.port;
    cfg.name = impl_->settings.name;
    cfg.code = impl_->settings.code;
    impl_->scanner.Reset();
    std::string error;
    if (!impl_->session.Start(cfg, &error)) {
        if (info) *info = "LAN failed to start: " + error;
        return false;
    }
    impl_->joinedAddress = address;
    if (info) {
        char line[128];
        std::snprintf(line, sizeof(line), "LAN joining %s:%u", address.c_str(), cfg.port);
        *info = line;
    }
    return true;
}

void Link::Stop() {
    impl_->session.Stop();
    impl_->joinedAddress.clear();
}

const Settings& Link::settings() const { return impl_->settings; }

State Link::state() const {
    if (!impl_->session.running()) return State::Off;
    if (impl_->session.mode() == coop_net::Mode::Host) return State::Hosting;
    return impl_->session.connected() ? State::Connected : State::Connecting;
}

bool Link::Running() const { return impl_->session.running(); }
bool Link::Connected() const { return impl_->session.connected(); }
bool Link::IsHost() const { return impl_->session.mode() == coop_net::Mode::Host; }
int Link::LocalId() const { return impl_->session.localId(); }
std::string Link::JoinedAddress() const { return impl_->joinedAddress; }

int Link::RemoteCount() const {
    int n = 0;
    for (int i = 0; i < kMaxPlayers; ++i) n += Present(i) ? 1 : 0;
    return n;
}

std::vector<std::string> Link::PlayerNames() const {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < coop_net::kMaxPlayers; ++i) {
        if (const coop_net::Peer* peer = impl_->session.peer(i)) names.emplace_back(peer->name);
    }
    return names;
}

std::vector<std::string> Link::LocalAddresses() const {
    std::vector<std::string> out;
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return out;
    for (const auto& li : coop_net::LocalInterfaces()) out.push_back(coop_net::AddrToString(li.addr));
    WSACleanup();
    return out;
}

void Link::Poll(std::uint64_t nowMs) { impl_->session.Poll(nowMs); }
void Link::Send(const PlayerState& local) { impl_->session.SendState(ToWire(local)); }

bool Link::Present(int id) const {
    if (id < 0 || id >= kMaxPlayers) return false;
    const coop_net::Peer* peer = impl_->session.peer(static_cast<std::size_t>(id));
    return peer && !peer->track.Empty();
}

bool Link::Sample(int id, std::uint64_t nowMs, PlayerState& out, char* name) const {
    if (id < 0 || id >= kMaxPlayers) return false;
    const coop_net::Peer* peer = impl_->session.peer(static_cast<std::size_t>(id));
    if (!peer) return false;
    coop_net::State wire;
    if (!peer->track.Sample(nowMs, wire)) return false;
    out = FromWire(wire);
    if (name) {
        std::snprintf(name, coop_net::kNameBytes + 1, "%s", peer->name);
    }
    return true;
}

bool Link::ScanStart(std::uint64_t nowMs) {
    return impl_->scanner.Start(impl_->settings.port, impl_->settings.code, nowMs);
}

void Link::ScanPoll(std::uint64_t nowMs) { impl_->scanner.Poll(nowMs); }
bool Link::Scanning() const { return impl_->scanner.active(); }

std::vector<HostEntry> Link::Hosts() const {
    std::vector<HostEntry> out;
    for (const auto& h : impl_->scanner.hosts()) {
        HostEntry e;
        e.name = h.name;
        e.address = coop_net::AddrToString(h.addr);
        if (e.address.rfind("127.", 0) == 0) continue; // loopback is the scanner's own probe, never a joinable game
        e.port = ntohs(h.addr.sin_port);
        e.players = h.players;
        e.maxPlayers = h.maxPlayers;
        out.push_back(std::move(e));
    }
    return out;
}

} // namespace coop_net_api
