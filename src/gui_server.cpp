#include "stretchctl/gui_server.hpp"
#include "gui_page.hpp"
#include "stretchctl/json.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <iostream>
#include <optional>
#include <sstream>
#include <thread>
#include <vector>

namespace stretchctl {

namespace {

void send_all(SOCKET s, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        int n = send(s, data.data() + static_cast<int>(sent), static_cast<int>(data.size() - sent), 0);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string url_decode(std::string s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int hi = hex(s[i + 1]), lo = hex(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>(hi * 16 + lo));
                i += 2;
                continue;
            }
        }
        out.push_back(s[i] == '+' ? ' ' : s[i]);
    }
    return out;
}

std::string scaling_label(ScalingMode m) {
    switch (m) {
        case ScalingMode::Full:      return "Penuh (stretch)";
        case ScalingMode::Aspect:    return "Jaga rasio";
        case ScalingMode::Center:    return "Tengah";
        case ScalingMode::Identity:  return "Bawaan (1:1)";
        case ScalingMode::Preferred: return "Preferensi driver";
        case ScalingMode::Custom:    return "Kustom";
        default:                     return "Tidak diketahui";
    }
}

std::string scaling_key(ScalingMode m) {
    switch (m) {
        case ScalingMode::Full:     return "full";
        case ScalingMode::Aspect:   return "aspect";
        case ScalingMode::Center:   return "center";
        case ScalingMode::Identity: return "identity";
        default:                    return "";
    }
}

std::string vendor_label(GpuVendor v) {
    switch (v) {
        case GpuVendor::Nvidia:         return "NVIDIA";
        case GpuVendor::Amd:            return "AMD";
        case GpuVendor::Intel:          return "Intel";
        case GpuVendor::MicrosoftBasic: return "Basic Display Driver";
        default:                        return "Unknown";
    }
}

JsonObject err_obj(const std::string& msg) {
    JsonObject o;
    o["ok"] = JsonValue(false);
    o["message"] = JsonValue(msg);
    return o;
}

JsonObject ok_obj(const std::string& msg = "") {
    JsonObject o;
    o["ok"] = JsonValue(true);
    if (!msg.empty()) o["message"] = JsonValue(msg);
    return o;
}

const JsonValue* jget(const JsonValue& v, const char* key) {
    return v.find(key);
}

std::string jstr(const JsonValue& v, const char* key, const std::string& fallback = "") {
    const JsonValue* p = v.find(key);
    return (p && p->is_string()) ? p->as_string() : fallback;
}

} // namespace

GuiServer::GuiServer(AppPaths& paths,
                     IDisplayBackend& backend,
                     ConfigManager& config_mgr,
                     ProfileManager& profile_mgr,
                     BackupManager& backup_mgr,
                     AppConfig& config,
                     Logger& logger)
    : paths_(paths),
      backend_(backend),
      config_mgr_(config_mgr),
      profile_mgr_(profile_mgr),
      backup_mgr_(backup_mgr),
      config_(config),
      logger_(logger) {}

void GuiServer::stop() {
    running_ = false;
}

void GuiServer::watchdog_loop() {
    while (running_) {
        BackupSnapshot snap;
        bool do_revert = false;
        {
            std::lock_guard<std::mutex> lk(pending_mutex_);
            if (pending_.active && std::chrono::steady_clock::now() >= pending_.deadline) {
                snap = pending_.snapshot;
                pending_.active = false;
                do_revert = true;
            }
        }
        if (do_revert) {
            logger_.warn("GUI: change not confirmed in time; reverting backup " + snap.id);
            std::lock_guard<std::mutex> lk(ops_mutex_);
            backend_.restore_snapshot(snap.monitors);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
}

bool GuiServer::revert_pending_locked() {
    BackupSnapshot snap;
    {
        std::lock_guard<std::mutex> lk(pending_mutex_);
        if (!pending_.active) return false;
        snap = pending_.snapshot;
        pending_.active = false;
    }
    backend_.restore_snapshot(snap.monitors);
    logger_.info("GUI: reverted pending change (backup " + snap.id + ")");
    return true;
}

namespace {

std::optional<std::uint32_t> pick_refresh(const MonitorInfo& mon, std::uint32_t w, std::uint32_t h,
                                          std::optional<std::uint32_t> requested) {
    if (requested) return requested;
    for (const auto& m : mon.supported_modes) {
        if (m.width == w && m.height == h && m.refresh_hz > 0) {
            if (m.refresh_hz == mon.current_refresh_hz) return m.refresh_hz;
        }
    }
    for (const auto& m : mon.supported_modes) {
        if (m.width == w && m.height == h && m.refresh_hz > 0) return m.refresh_hz;
    }
    return std::nullopt;
}

} // namespace

std::string GuiServer::handle_request(const std::string& method,
                                      const std::string& path,
                                      const std::string& query,
                                      const std::string& body) {
    auto parse_body = [&](JsonValue& out, std::string& err) -> bool {
        if (body.empty()) {
            out = JsonValue(JsonObject{});
            return true;
        }
        try {
            out = JsonValue::parse(body);
        } catch (const std::exception& e) {
            err = std::string("Body JSON tidak valid: ") + e.what();
            return false;
        }
        if (!out.is_object()) {
            err = "Body harus objek JSON.";
            return false;
        }
        return true;
    };

    if (method == "GET" && (path == "/" || path == "/index.html")) {
        return "HTML:" + std::string(kGuiHtml);
    }

    if (path == "/api/state") {
        std::vector<MonitorInfo> monitors;
        std::string err;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        JsonArray marr;
        for (const auto& m : monitors) {
            JsonObject mo;
            mo["device"] = JsonValue(m.device_name);
            mo["name"] = JsonValue(m.friendly_name.empty() ? m.device_name : m.friendly_name);
            mo["friendly"] = JsonValue(m.friendly_name);
            mo["gpu"] = JsonValue(m.gpu.name.empty() ? m.adapter_name : m.gpu.name);
            mo["vendor"] = JsonValue(vendor_label(m.gpu.vendor));
            mo["current"] = JsonValue(std::to_string(m.current_width) + "x" + std::to_string(m.current_height));
            mo["hz"] = JsonValue(static_cast<int>(m.current_refresh_hz));
            mo["aspect"] = JsonValue(format_aspect_ratio(m.current_width, m.current_height));
            mo["native"] = (m.native_width && m.native_height)
                               ? JsonValue(std::to_string(m.native_width) + "x" + std::to_string(m.native_height))
                               : JsonValue("");
            mo["scaling"] = JsonValue(scaling_label(m.scaling));
            mo["scaling_key"] = JsonValue(scaling_key(m.scaling));
            mo["primary"] = JsonValue(m.is_primary);
            marr.push_back(JsonValue(std::move(mo)));
        }

        JsonObject o = ok_obj();
        o["monitors"] = JsonValue(std::move(marr));
        o["selected"] = JsonValue(config_.selected_monitor_id);
        o["version"] = JsonValue(STRETCHCTL_VERSION);

        {
            std::lock_guard<std::mutex> lk(pending_mutex_);
            JsonObject p;
            p["active"] = JsonValue(pending_.active);
            if (pending_.active) {
                auto left = std::chrono::duration_cast<std::chrono::seconds>(
                                pending_.deadline - std::chrono::steady_clock::now())
                                .count();
                p["remaining"] = JsonValue(static_cast<int>(std::max<long long>(0, left)));
                p["description"] = JsonValue(pending_.description);
            }
            o["pending"] = JsonValue(std::move(p));
        }

        JsonArray prows;
        std::vector<DisplayProfile> profs;
        std::string perr;
        if (profile_mgr_.list(profs, perr)) {
            for (const auto& pr : profs) {
                JsonObject po;
                po["name"] = JsonValue(pr.name);
                po["description"] = JsonValue(pr.description);
                prows.push_back(JsonValue(std::move(po)));
            }
        }
        o["profiles"] = JsonValue(std::move(prows));

        JsonArray brows;
        std::vector<BackupSnapshot> bks;
        std::string berr;
        if (backup_mgr_.list(bks, berr)) {
            std::sort(bks.begin(), bks.end(), [](const BackupSnapshot& a, const BackupSnapshot& b) {
                return a.created_at > b.created_at;
            });
            for (std::size_t i = 0; i < bks.size() && i < 8; ++i) {
                JsonObject bo;
                bo["id"] = JsonValue(bks[i].id);
                bo["created"] = JsonValue(bks[i].created_at);
                bo["note"] = JsonValue(bks[i].note);
                brows.push_back(JsonValue(std::move(bo)));
            }
        }
        o["backups"] = JsonValue(std::move(brows));

        return "JSON:" + JsonValue(std::move(o)).dump(0);
    }

    if (path == "/api/modes" && method == "GET") {
        auto get_q = [&](const char* key) -> std::string {
            for (const auto& part_raw : [&] {
                     std::vector<std::string> parts;
                     std::stringstream ss(query);
                     std::string item;
                     while (std::getline(ss, item, '&')) parts.push_back(item);
                     return parts;
                 }()) {
                auto eq = part_raw.find('=');
                std::string k = part_raw.substr(0, eq);
                std::string v = eq == std::string::npos ? "" : url_decode(part_raw.substr(eq + 1));
                if (k == key) return v;
            }
            return {};
        };

        std::vector<MonitorInfo> monitors;
        std::string err;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        std::string selq = get_q("monitor");
        if (selq.empty()) selq = config_.selected_monitor_id;
        auto target = resolve_monitor_selector(monitors, selq, err);
        if (!target.has_value()) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }

        std::string aspect = get_q("aspect");
        std::vector<GroupedResolution> groups;
        for (auto& g : group_resolutions(*target, aspect)) {
            if (g.width == 0 || g.height == 0) continue;
            g.refresh_hz_list.erase(
                std::remove_if(g.refresh_hz_list.begin(), g.refresh_hz_list.end(),
                               [](std::uint32_t hz) { return hz == 0; }),
                g.refresh_hz_list.end());
            groups.push_back(std::move(g));
        }
        std::sort(groups.begin(), groups.end(), [](const GroupedResolution& a, const GroupedResolution& b) {
            return a.width * a.height > b.width * b.height;
        });

        JsonArray marr;
        for (auto& g : groups) {
            JsonObject go;
            go["w"] = JsonValue(g.width);
            go["h"] = JsonValue(g.height);
            go["aspect"] = JsonValue(format_aspect_ratio(g.width, g.height));
            JsonArray hz;
            auto hz_sorted = g.refresh_hz_list;
            std::sort(hz_sorted.begin(), hz_sorted.end(), std::greater<std::uint32_t>());
            for (auto h : hz_sorted) hz.push_back(JsonValue(h));
            go["hz"] = JsonValue(std::move(hz));
            marr.push_back(JsonValue(std::move(go)));
        }
        JsonObject o = ok_obj();
        o["monitor"] = JsonValue(target->device_name);
        o["modes"] = JsonValue(std::move(marr));
        return "JSON:" + JsonValue(std::move(o)).dump(0);
    }

    if (path == "/api/keep" && method == "POST") {
        std::lock_guard<std::mutex> lk(pending_mutex_);
        pending_.active = false;
        logger_.info("GUI: change kept by user.");
        return "JSON:" + JsonValue(ok_obj("Penyimpanan dikonfirmasi — pengaturan layar tetap.")).dump(0);
    }

    if (path == "/api/revert" && method == "POST") {
        std::lock_guard<std::mutex> lk(ops_mutex_);
        bool did = revert_pending_locked();
        return "JSON:" + JsonValue(did ? ok_obj("Perubahan dibatalkan, layar kembali ke pengaturan sebelumnya.")
                                       : err_obj("Tidak ada perubahan yang tertunda.")).dump(0);
    }

    if (path == "/api/set" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);

        std::uint32_t w = 0, h = 0;
        std::optional<std::uint32_t> hz;
        std::string res = jstr(bj, "resolution");
        if (!parse_resolution_string(res, w, h, hz, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        const JsonValue* hzv = jget(bj, "hz");
        if (hzv && hzv->is_number()) hz = static_cast<std::uint32_t>(hzv->as_int());

        std::optional<ScalingMode> sc;
        std::string scs = jstr(bj, "scaling");
        if (scs != "keep" && !scs.empty()) {
            auto parsed = parse_scaling_mode(scs);
            if (!parsed) {
                return "JSON:" + JsonValue(err_obj("Mode stretch tidak dikenal: " + scs)).dump(0);
            }
            sc = parsed;
        }

        std::lock_guard<std::mutex> lk(ops_mutex_);
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        std::string selq = jstr(bj, "monitor");
        if (selq.empty()) selq = config_.selected_monitor_id;
        auto target = resolve_monitor_selector(monitors, selq, err);
        if (!target.has_value()) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }

        OperationResult val = backend_.validate_mode(*target, w, h, hz);
        if (!val.success) {
            return "JSON:" + JsonValue(err_obj("Mode " + std::to_string(w) + "x" + std::to_string(h) +
                                               " tidak didukung monitor ini.")).dump(0);
        }
        if (!hz.has_value()) hz = pick_refresh(*target, w, h, std::nullopt);

        BackupSnapshot snap = BackupManager::capture_snapshot(
            monitors, "Auto-backup before GUI set " + std::to_string(w) + "x" + std::to_string(h));
        if (config_.auto_backup) {
            std::string berr;
            backup_mgr_.save(snap, berr);
        }

        OperationResult res_applied = backend_.apply_mode(*target, w, h, hz, sc);
        if (!res_applied.success) {
            return "JSON:" + JsonValue(err_obj(res_applied.message)).dump(0);
        }

        int timeout = config_.confirm_timeout_sec > 0 ? config_.confirm_timeout_sec : 15;
        {
            std::lock_guard<std::mutex> plk(pending_mutex_);
            pending_.active = true;
            pending_.snapshot = snap;
            pending_.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
            pending_.timeout_sec = timeout;
            pending_.description = "Resolusi " + std::to_string(w) + "x" + std::to_string(h) +
                                   (sc.has_value() ? " (stretch: " + scaling_label(*sc) + ")" : "");
        }
        logger_.info("GUI applied mode " + std::to_string(w) + "x" + std::to_string(h) + " on " + target->device_name);

        JsonObject o = ok_obj("Resolusi " + std::to_string(w) + "x" + std::to_string(h) +
                              " diterapkan. Cek banner di atas ya!");
        o["pending"] = JsonValue(true);
        o["remaining"] = JsonValue(timeout);
        return "JSON:" + JsonValue(std::move(o)).dump(0);
    }

    if (path == "/api/native" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);

        std::lock_guard<std::mutex> lk(ops_mutex_);
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        std::string selq = jstr(bj, "monitor");
        if (selq.empty()) selq = config_.selected_monitor_id;
        auto target = resolve_monitor_selector(monitors, selq, err);
        if (!target.has_value()) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        if (target->native_width == 0 || target->native_height == 0) {
            return "JSON:" + JsonValue(err_obj("Resolusi asli monitor tidak terdeteksi.")).dump(0);
        }

        BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before GUI native restore");
        if (config_.auto_backup) {
            std::string berr;
            backup_mgr_.save(snap, berr);
        }

        std::optional<std::uint32_t> hz = target->native_refresh_hz > 0
                                              ? std::optional<std::uint32_t>(target->native_refresh_hz)
                                              : std::nullopt;
        OperationResult r = backend_.apply_mode(*target, target->native_width, target->native_height, hz, std::nullopt);
        if (!r.success && hz.has_value()) {
            r = backend_.apply_mode(*target, target->native_width, target->native_height, std::nullopt, std::nullopt);
        }
        if (!r.success) {
            return "JSON:" + JsonValue(err_obj(r.message)).dump(0);
        }

        int timeout = config_.confirm_timeout_sec > 0 ? config_.confirm_timeout_sec : 15;
        {
            std::lock_guard<std::mutex> plk(pending_mutex_);
            pending_.active = true;
            pending_.snapshot = snap;
            pending_.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
            pending_.timeout_sec = timeout;
            pending_.description = "Kembali ke resolusi asli " + std::to_string(target->native_width) + "x" +
                                   std::to_string(target->native_height);
        }
        JsonObject o = ok_obj("Resolusi asli (" + std::to_string(target->native_width) + "x" +
                              std::to_string(target->native_height) + ") diterapkan.");
        o["pending"] = JsonValue(true);
        o["remaining"] = JsonValue(timeout);
        return "JSON:" + JsonValue(std::move(o)).dump(0);
    }

    if (path == "/api/scaling" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        auto mode = parse_scaling_mode(jstr(bj, "mode"));
        if (!mode) {
            return "JSON:" + JsonValue(err_obj("Mode stretch tidak dikenal.")).dump(0);
        }

        std::lock_guard<std::mutex> lk(ops_mutex_);
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        std::string selq = jstr(bj, "monitor");
        if (selq.empty()) selq = config_.selected_monitor_id;
        auto target = resolve_monitor_selector(monitors, selq, err);
        if (!target.has_value()) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }

        BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before GUI scaling change");
        if (config_.auto_backup) {
            std::string berr;
            backup_mgr_.save(snap, berr);
        }

        OperationResult r = backend_.set_scaling(*target, *mode);
        if (!r.success) {
            JsonObject o = err_obj(r.message);
            JsonArray gd;
            for (const auto& g : r.guidance) gd.push_back(JsonValue(g));
            o["guidance"] = JsonValue(std::move(gd));
            o["unsupported"] = JsonValue(r.unsupported);
            return "JSON:" + JsonValue(std::move(o)).dump(0);
        }
        return "JSON:" + JsonValue(ok_obj(r.message)).dump(0);
    }

    if (path == "/api/monitor/select" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        auto target = resolve_monitor_selector(monitors, jstr(bj, "monitor"), err);
        if (!target.has_value()) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        config_.selected_monitor_id = target->device_name;
        std::string serr;
        if (!config_mgr_.save(config_, serr)) {
            return "JSON:" + JsonValue(err_obj(serr)).dump(0);
        }
        return "JSON:" + JsonValue(ok_obj("Monitor utama untuk GUI: " + target->friendly_name)).dump(0);
    }

    if (path == "/api/profiles/save" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        std::string name = jstr(bj, "name");
        if (!ProfileManager::is_valid_profile_name(name, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        DisplayProfile p = ProfileManager::build_from_monitors(name, jstr(bj, "description"), monitors);
        std::string serr;
        if (!profile_mgr_.save(p, true, serr)) {
            return "JSON:" + JsonValue(err_obj(serr)).dump(0);
        }
        return "JSON:" + JsonValue(ok_obj("Preset '" + name + "' disimpan.")).dump(0);
    }

    if (path == "/api/profiles/delete" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        std::string rerr;
        if (!profile_mgr_.remove(jstr(bj, "name"), rerr)) {
            return "JSON:" + JsonValue(err_obj(rerr)).dump(0);
        }
        return "JSON:" + JsonValue(ok_obj("Preset dihapus.")).dump(0);
    }

    if (path == "/api/profiles/apply" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        DisplayProfile profile;
        std::string lerr;
        if (!profile_mgr_.load(jstr(bj, "name"), profile, lerr)) {
            return "JSON:" + JsonValue(err_obj(lerr)).dump(0);
        }

        std::lock_guard<std::mutex> lk(ops_mutex_);
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            return "JSON:" + JsonValue(err_obj(err)).dump(0);
        }
        BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before GUI profile apply");
        if (config_.auto_backup) {
            std::string berr;
            backup_mgr_.save(snap, berr);
        }
        OperationResult r = backend_.restore_snapshot(profile.monitors);
        if (!r.success) {
            return "JSON:" + JsonValue(err_obj(r.message)).dump(0);
        }
        int timeout = config_.confirm_timeout_sec > 0 ? config_.confirm_timeout_sec : 15;
        {
            std::lock_guard<std::mutex> plk(pending_mutex_);
            pending_.active = true;
            pending_.snapshot = snap;
            pending_.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
            pending_.timeout_sec = timeout;
            pending_.description = "Preset '" + profile.name + "' diterapkan";
        }
        JsonObject o = ok_obj("Preset '" + profile.name + "' diterapkan. Cek banner di atas ya!");
        o["pending"] = JsonValue(true);
        o["remaining"] = JsonValue(timeout);
        return "JSON:" + JsonValue(std::move(o)).dump(0);
    }

    if (path == "/api/restore" && method == "POST") {
        JsonValue bj;
        std::string err;
        if (!parse_body(bj, err)) return "JSON:" + JsonValue(err_obj(err)).dump(0);
        std::string id = jstr(bj, "id");

        std::lock_guard<std::mutex> lk(ops_mutex_);
        {
            std::lock_guard<std::mutex> plk(pending_mutex_);
            pending_.active = false;
        }
        BackupSnapshot snap;
        std::string lerr;
        bool loaded = id.empty() ? backup_mgr_.load_latest(snap, lerr) : backup_mgr_.load(id, snap, lerr);
        if (!loaded) {
            return "JSON:" + JsonValue(err_obj(lerr)).dump(0);
        }
        OperationResult r = backend_.restore_snapshot(snap.monitors);
        if (!r.success) {
            return "JSON:" + JsonValue(err_obj(r.message)).dump(0);
        }
        return "JSON:" + JsonValue(ok_obj("Pengaturan '" + snap.id + "' dipulihkan.")).dump(0);
    }

    return "JSON:404:" + JsonValue(err_obj("Endpoint tidak ditemukan: " + method + " " + path)).dump(0);
}

int GuiServer::serve(int port, bool open_browser) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "Gagal inisialisasi Winsock.\n";
        return 1;
    }

    SOCKET srv = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (srv == INVALID_SOCKET) {
        std::cerr << "Gagal membuat socket.\n";
        return 1;
    }
    BOOL reuse = TRUE;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    bool bound = false;
    int actual_port = port;
    for (int attempt = 0; attempt < 10 && !bound; ++attempt) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(static_cast<u_short>(actual_port));
        if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            bound = true;
            break;
        }
        ++actual_port;
    }
    if (!bound || listen(srv, 16) == SOCKET_ERROR) {
        std::cerr << "Gagal listen pada port " << port << ".." << actual_port << "\n";
        closesocket(srv);
        return 1;
    }

    DWORD accept_timeout = 1000;
    setsockopt(srv, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&accept_timeout), sizeof(accept_timeout));

    running_ = true;
    watchdog_ = std::thread([this] { watchdog_loop(); });

    std::string url = "http://127.0.0.1:" + std::to_string(actual_port) + "/";
    std::cout << "🎄 StretchCTL GUI berjalan di " << url << "\n";
    std::cout << "   Buka di browser, lalu tutup jendela ini dengan Ctrl+C.\n";
    logger_.info("GUI server listening on " + url);

    if (open_browser) {
        ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    while (running_) {
        SOCKET cli = accept(srv, nullptr, nullptr);
        if (cli == INVALID_SOCKET) continue;

        DWORD tmo = 5000;
        setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tmo), sizeof(tmo));
        setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tmo), sizeof(tmo));

        std::thread([this, cli] {
            std::string raw;
            char buf[4096];
            std::size_t header_end = std::string::npos;
            while ((header_end = raw.find("\r\n\r\n")) == std::string::npos) {
                int n = recv(cli, buf, sizeof(buf), 0);
                if (n <= 0) break;
                raw.append(buf, static_cast<std::size_t>(n));
                if (raw.size() > 2 * 1024 * 1024) break;
            }
            if (header_end != std::string::npos) {
                std::string head = raw.substr(0, header_end);
                std::string body = raw.substr(header_end + 4);

                std::istringstream hs(head);
                std::string line;
                std::getline(hs, line);
                std::istringstream rl(line);
                std::string method, target, proto;
                rl >> method >> target >> proto;

                std::size_t content_len = 0;
                std::string l;
                while (std::getline(hs, l)) {
                    if (!l.empty() && l.back() == '\r') l.pop_back();
                    if (lower(l.substr(0, 14)) == "content-length:") {
                        try { content_len = static_cast<std::size_t>(std::stoul(l.substr(15))); } catch (...) {}
                    }
                }
                while (body.size() < content_len) {
                    int n = recv(cli, buf, sizeof(buf), 0);
                    if (n <= 0) break;
                    body.append(buf, static_cast<std::size_t>(n));
                }

                std::string path = target, query;
                auto qm = path.find('?');
                if (qm != std::string::npos) {
                    query = path.substr(qm + 1);
                    path = path.substr(0, qm);
                }
                path = url_decode(path);

                std::string out = handle_request(method, path, query, body);

                std::string status = "200 OK";
                std::string ctype = "application/json; charset=utf-8";
                std::string payload;
                if (out.rfind("HTML:", 0) == 0) {
                    payload = out.substr(5);
                    ctype = "text/html; charset=utf-8";
                } else if (out.rfind("JSON:404:", 0) == 0) {
                    status = "404 Not Found";
                    payload = out.substr(9);
                } else if (out.rfind("JSON:", 0) == 0) {
                    payload = out.substr(5);
                } else {
                    payload = out;
                }

                std::ostringstream resp;
                resp << "HTTP/1.1 " << status << "\r\n"
                     << "Content-Type: " << ctype << "\r\n"
                     << "Content-Length: " << payload.size() << "\r\n"
                     << "Cache-Control: no-store\r\n"
                     << "Connection: close\r\n\r\n"
                     << payload;
                std::string r = resp.str();
                send_all(cli, r);
            }
            shutdown(cli, SD_SEND);
            closesocket(cli);
        }).detach();
    }

    if (watchdog_.joinable()) watchdog_.join();
    closesocket(srv);
    WSACleanup();
    return 0;
}

} // namespace stretchctl
