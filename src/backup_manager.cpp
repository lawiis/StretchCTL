#include "stretchctl/backup_manager.hpp"
#include "stretchctl/json.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#endif

namespace stretchctl {

namespace {

std::atomic<std::uint64_t> g_backup_seq{0};

std::string generate_backup_id() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm tm_utc{};
#ifdef _WIN32
    gmtime_s(&tm_utc, &t);
#else
    gmtime_r(&t, &tm_utc);
#endif
    std::uint64_t seq = ++g_backup_seq;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "bkp_%04d%02d%02d_%02d%02d%02d_%03lld_%llu",
                  tm_utc.tm_year + 1900,
                  tm_utc.tm_mon + 1,
                  tm_utc.tm_mday,
                  tm_utc.tm_hour,
                  tm_utc.tm_min,
                  tm_utc.tm_sec,
                  static_cast<long long>(ms),
                  static_cast<unsigned long long>(seq));
    return std::string(buf);
}

} // namespace

BackupManager::BackupManager(const AppPaths& paths) : paths_(paths) {}

std::filesystem::path BackupManager::backup_path(const std::string& id) const {
    return paths_.backups_dir() / (id + ".json");
}

BackupSnapshot BackupManager::capture_snapshot(const std::vector<MonitorInfo>& monitors,
                                               const std::string& note) {
    BackupSnapshot snap;
    snap.schema_version = kCurrentSchemaVersion;
    snap.id = generate_backup_id();
    snap.created_at = current_iso8601_utc();
    snap.note = note;
    for (const auto& m : monitors) {
        if (!m.is_active || !m.is_connected) continue;
        ProfileMonitorEntry e;
        e.device_name = m.device_name;
        e.friendly_name = m.friendly_name;
        e.device_id = m.device_id;
        e.width = m.current_width;
        e.height = m.current_height;
        e.refresh_hz = m.current_refresh_hz;
        e.scaling = m.scaling;
        e.orientation = m.orientation;
        e.is_primary = m.is_primary;
        e.pos_x = m.pos_x;
        e.pos_y = m.pos_y;
        snap.monitors.push_back(std::move(e));
    }
    return snap;
}

std::string BackupManager::to_json_text(const BackupSnapshot& snapshot) {
    JsonObject root;
    root["schema_version"] = JsonValue(snapshot.schema_version);
    root["id"] = JsonValue(snapshot.id);
    root["created_at"] = JsonValue(snapshot.created_at);
    root["note"] = JsonValue(snapshot.note);

    JsonArray arr;
    for (const auto& e : snapshot.monitors) {
        JsonObject obj;
        obj["device_name"] = JsonValue(e.device_name);
        obj["friendly_name"] = JsonValue(e.friendly_name);
        obj["device_id"] = JsonValue(e.device_id);
        obj["width"] = JsonValue(e.width);
        obj["height"] = JsonValue(e.height);
        obj["refresh_hz"] = JsonValue(e.refresh_hz);
        obj["scaling"] = JsonValue(to_string(e.scaling));
        obj["orientation_deg"] = JsonValue(static_cast<int>(e.orientation));
        obj["is_primary"] = JsonValue(e.is_primary);
        obj["pos_x"] = JsonValue(e.pos_x);
        obj["pos_y"] = JsonValue(e.pos_y);
        arr.push_back(JsonValue(std::move(obj)));
    }
    root["monitors"] = JsonValue(std::move(arr));
    return JsonValue(std::move(root)).dump(2) + "\n";
}

bool BackupManager::from_json_text(const std::string& json_text,
                                   BackupSnapshot& out_snapshot,
                                   std::string& out_error) {
    try {
        JsonValue root = JsonValue::parse(json_text);
        if (!root.is_object()) {
            out_error = "Backup root must be a JSON object.";
            return false;
        }
        out_snapshot = BackupSnapshot{};
        if (const auto* sv = root.find("schema_version")) {
            out_snapshot.schema_version = static_cast<int>(sv->as_int(1));
        }
        if (const auto* iv = root.find("id")) out_snapshot.id = iv->as_string_or("");
        if (out_snapshot.id.empty()) {
            out_error = "Backup JSON missing 'id'.";
            return false;
        }
        if (const auto* cv = root.find("created_at")) out_snapshot.created_at = cv->as_string_or("");
        if (const auto* nv = root.find("note")) out_snapshot.note = nv->as_string_or("");

        const auto* mv = root.find("monitors");
        if (!mv || !mv->is_array() || mv->as_array().empty()) {
            out_error = "Backup JSON missing non-empty 'monitors' array.";
            return false;
        }
        for (const auto& v : mv->as_array()) {
            if (!v.is_object()) {
                out_error = "Backup monitor entry must be an object.";
                return false;
            }
            ProfileMonitorEntry e;
            const auto* wv = v.find("width");
            const auto* hv = v.find("height");
            if (!wv || !hv) {
                out_error = "Backup monitor entry missing width/height.";
                return false;
            }
            e.width = static_cast<std::uint32_t>(wv->as_int(0));
            e.height = static_cast<std::uint32_t>(hv->as_int(0));
            if (e.width < 320 || e.height < 200) {
                out_error = "Backup monitor entry has invalid resolution.";
                return false;
            }
            if (const auto* rv = v.find("refresh_hz")) e.refresh_hz = static_cast<std::uint32_t>(rv->as_int(0));
            if (const auto* dv = v.find("device_name")) e.device_name = dv->as_string_or("");
            if (const auto* fv = v.find("friendly_name")) e.friendly_name = fv->as_string_or("");
            if (const auto* idv = v.find("device_id")) e.device_id = idv->as_string_or("");
            if (const auto* scv = v.find("scaling")) {
                e.scaling = parse_scaling_mode(scv->as_string_or("")).value_or(ScalingMode::Unknown);
            }
            if (const auto* ov = v.find("orientation_deg")) {
                e.orientation = parse_orientation(static_cast<int>(ov->as_int(0))).value_or(Orientation::Landscape);
            }
            if (const auto* pv = v.find("is_primary")) e.is_primary = pv->as_bool(false);
            if (const auto* px = v.find("pos_x")) e.pos_x = static_cast<std::int32_t>(px->as_int(0));
            if (const auto* py = v.find("pos_y")) e.pos_y = static_cast<std::int32_t>(py->as_int(0));
            out_snapshot.monitors.push_back(std::move(e));
        }
        return true;
    } catch (const JsonError& e) {
        out_error = std::string("Invalid backup JSON: ") + e.what();
        return false;
    }
}

bool BackupManager::save(const BackupSnapshot& snapshot, std::string& out_error) const {
    if (snapshot.id.empty() || snapshot.monitors.empty()) {
        out_error = "Cannot save empty backup snapshot.";
        return false;
    }
    auto path = backup_path(snapshot.id);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        out_error = "Unable to open backup file for writing: " + path.string();
        return false;
    }
    ofs << to_json_text(snapshot);
    if (!ofs) {
        out_error = "Failed writing backup file: " + path.string();
        return false;
    }
    return true;
}

bool BackupManager::load(const std::string& id, BackupSnapshot& out_snapshot, std::string& out_error) const {
    if (id.find("..") != std::string::npos || id.find('/') != std::string::npos || id.find('\\') != std::string::npos) {
        out_error = "Invalid backup ID '" + id + "'.";
        return false;
    }
    auto path = backup_path(id);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        out_error = "Backup '" + id + "' not found.";
        return false;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        out_error = "Unable to read backup file: " + path.string();
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return from_json_text(ss.str(), out_snapshot, out_error);
}

bool BackupManager::list(std::vector<BackupSnapshot>& out_snapshots, std::string& out_error) const {
    out_snapshots.clear();
    std::error_code ec;
    if (!std::filesystem::exists(paths_.backups_dir(), ec)) {
        return true;
    }
    for (const auto& entry : std::filesystem::directory_iterator(paths_.backups_dir(), ec)) {
        if (ec) {
            out_error = "Failed reading backups directory: " + ec.message();
            return false;
        }
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        std::ifstream ifs(entry.path(), std::ios::binary);
        if (!ifs) continue;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        BackupSnapshot snap;
        std::string err;
        if (from_json_text(ss.str(), snap, err)) {
            out_snapshots.push_back(std::move(snap));
        }
    }
    // Sort newest first by created_at then id
    std::sort(out_snapshots.begin(), out_snapshots.end(), [](const BackupSnapshot& a, const BackupSnapshot& b) {
        if (a.created_at != b.created_at) return a.created_at > b.created_at;
        return a.id > b.id;
    });
    return true;
}

bool BackupManager::load_latest(BackupSnapshot& out_snapshot, std::string& out_error) const {
    std::vector<BackupSnapshot> all;
    if (!list(all, out_error)) {
        return false;
    }
    if (all.empty()) {
        out_error = "No backups found in '" + paths_.backups_dir().string() + "'.";
        return false;
    }
    out_snapshot = std::move(all.front());
    return true;
}

bool BackupManager::wait_for_user_confirmation(int timeout_sec,
                                               bool non_interactive_yes,
                                               const std::function<void(int remaining_sec)>& on_tick) {
    if (non_interactive_yes) {
        return true;
    }
    if (timeout_sec <= 0) {
        return false;
    }

#ifdef _WIN32
    HANDLE h_in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD console_mode = 0;
    bool is_console = (h_in != INVALID_HANDLE_VALUE) && (GetConsoleMode(h_in, &console_mode) != 0);
    if (is_console) {
        FlushConsoleInputBuffer(h_in);
    }

    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
    int last_reported = -1;

    while (true) {
        auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            return false;
        }
        int remaining = static_cast<int>(
            std::chrono::duration_cast<std::chrono::seconds>(deadline - now).count()) + 1;
        if (remaining > timeout_sec) remaining = timeout_sec;
        if (remaining != last_reported) {
            last_reported = remaining;
            if (on_tick) on_tick(remaining);
        }

        if (is_console) {
            DWORD wait_rc = WaitForSingleObject(h_in, 150);
            if (wait_rc == WAIT_OBJECT_0) {
                INPUT_RECORD rec{};
                DWORD read_count = 0;
                if (ReadConsoleInputW(h_in, &rec, 1, &read_count) && read_count > 0) {
                    if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
                        WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
                        WCHAR ch = rec.Event.KeyEvent.uChar.UnicodeChar;
                        if (ch == L'y' || ch == L'Y' || vk == VK_RETURN) {
                            return true;
                        }
                        if (ch == L'n' || ch == L'N' || vk == VK_ESCAPE) {
                            return false;
                        }
                    }
                }
            }
        } else {
            // Piped/non-console stdin without --yes: check if input is immediately available
            DWORD avail = 0;
            if (h_in != INVALID_HANDLE_VALUE && PeekNamedPipe(h_in, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                char ch = 0;
                DWORD read_bytes = 0;
                if (ReadFile(h_in, &ch, 1, &read_bytes, nullptr) && read_bytes > 0) {
                    if (ch == 'y' || ch == 'Y' || ch == '\n' || ch == '\r') return true;
                    if (ch == 'n' || ch == 'N') return false;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
    }
#else
    if (on_tick) on_tick(timeout_sec);
    return false;
#endif
}

} // namespace stretchctl
