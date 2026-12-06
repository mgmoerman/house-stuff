#include "Lighting.h"
#include "AppConfig.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <algorithm>
#include <memory>
#include <vector>
#include <strings.h>
#include <esp_matter.h>
#include <esp_matter_controller_client.h>
#include <esp_matter_controller_pairing_command.h>
#include <esp_matter_controller_read_command.h>
#include <esp_matter_controller_cluster_command.h>
#include <setup_payload/ManualSetupPayloadParser.h>
#include <platform/ConnectivityManager.h>

namespace {
using namespace esp_matter::controller;
using chip::app::StatusIB;
using chip::TLV::TLVReader;
struct Peer { uint64_t node; bool bridge; };
std::vector<Peer> peers;
std::vector<PanelLight> lights;
struct RoomAssignment { uint64_t node; uint16_t endpoint; LightRoom room; };
std::vector<RoomAssignment> roomAssignments;
constexpr size_t MAX_ROOM_ASSIGNMENTS = 64;
struct DetailJob {
  PanelLight light;
  bool bridge;
  unsigned step;
  bool whiteStateOnly = false;
};
constexpr unsigned COLOR_MODE_STEP = 8;
constexpr uint8_t WHITE_COLOR_MODE = 2;
std::vector<DetailJob> detailJobs;
uint32_t lastDetail = 0;
Preferences store;
uint64_t pending = 0;
bool pendingBridge = false;
bool ready = false;
uint32_t lastRefresh = 0;
const char *statusText = "Geen koppeling gestart";

bool read(uint64_t node, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
          attribute_report_cb_t report, read_command::read_done_cb_t done = nullptr,
          on_connect_failure_cb_t failed = nullptr) {
  auto *command = chip::Platform::New<read_command>(
      node, endpoint, cluster, attribute, READ_ATTRIBUTE, report, done, nullptr, failed);
  if (!command) return false;
  return command->send_command() == ESP_OK;
}

PanelLight *find(uint64_t node, uint16_t endpoint) {
  for (auto &light : lights)
    if (light.node == node && light.endpoint == endpoint) return &light;
  return nullptr;
}

LightRoom savedRoom(uint64_t node, uint16_t endpoint) {
  for (const auto &entry : roomAssignments) {
    if (entry.node == node && entry.endpoint == endpoint) return entry.room;
  }
  return LightRoom::Automatic;
}

bool roomNamePrefix(const char *name, const char *prefix) {
  const size_t length = strlen(prefix);
  if (strncasecmp(name, prefix, length) != 0) return false;
  const char end = name[length];
  return end == '\0' || end == ' ' || end == '-' || end == '_';
}

LightRoom resolvedRoom(const PanelLight &light) {
  if (light.room != LightRoom::Automatic) return light.room;
  if (roomNamePrefix(light.name, "Woonkamer") || roomNamePrefix(light.name, "Living room"))
    return LightRoom::LivingRoom;
  if (roomNamePrefix(light.name, "Kantoor") || roomNamePrefix(light.name, "Office"))
    return LightRoom::Office;
  return LightRoom::None;
}

void readDetails(const PanelLight &light, bool bridge, unsigned step) {
  if (step == 0) {
  read(light.node, bridge ? light.endpoint : 0, bridge ? 57 : 40, 5,
      [endpoint = light.endpoint](uint64_t node, const auto &, TLVReader *data, const StatusIB &) {
        auto *item = find(node, endpoint);
        chip::CharSpan label;
        if (!item || !data || data->Get(label) != CHIP_NO_ERROR || label.empty()) return;
        const size_t copied = std::min(label.size(), sizeof(item->name) - 1);
        memcpy(item->name, label.data(), copied);
        item->name[copied] = '\0';
      });
  } else if (step == 1) {
  read(light.node, light.endpoint, 768, 16394,
      [](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
        auto *item = find(node, path.mEndpointId);
        uint16_t caps = 0;
        if (item && data && data->Get(caps) == CHIP_NO_ERROR) {
          item->tunable = caps & 0x10;
          item->xyColor = caps & 0x08;
        }
      });
  } else if (step < 5) {
    constexpr uint32_t attributes[] = {7, 16395, 16396};
    const uint32_t attribute = attributes[step - 2];
    read(light.node, light.endpoint, 768, attribute,
        [attribute](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
          auto *item = find(node, path.mEndpointId);
          uint16_t value = 0;
          if (!item || !data || data->Get(value) != CHIP_NO_ERROR) return;
          if (attribute == 7) item->temperature = value;
          else if (attribute == 16395) item->coolest = value;
          else item->warmest = value;
        });
  } else if (step == 5) {
  read(light.node, light.endpoint, 8, 0,
      [](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
        auto *item = find(node, path.mEndpointId);
        uint8_t level = 0;
        if (item && data && data->Get(level) == CHIP_NO_ERROR) {
          item->level = level;
          item->dimmable = true;
        }
      });
  } else if (step == 6) {
    read(light.node, light.endpoint, 29, 1,
        [](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
          auto *item = find(node, path.mEndpointId);
          chip::TLV::TLVType container;
          if (!item || !data || data->EnterContainer(container) != CHIP_NO_ERROR) return;
          while (data->Next() == CHIP_NO_ERROR) {
            uint32_t cluster = 0;
            if (data->Get(cluster) == CHIP_NO_ERROR && cluster == 8) {
              item->dimmable = true;
              break;
            }
          }
        });
  } else if (step == 7 && !bridge) {
    read(light.node, 0, 40, 3,
        [endpoint = light.endpoint](uint64_t node, const auto &, TLVReader *data, const StatusIB &) {
          auto *item = find(node, endpoint);
          chip::CharSpan label;
          if (!item || strncmp(item->name, "Lamp ", 5) != 0 ||
              !data || data->Get(label) != CHIP_NO_ERROR || label.empty()) return;
          const size_t copied = std::min(label.size(), sizeof(item->name) - 1);
          memcpy(item->name, label.data(), copied);
          item->name[copied] = '\0';
        });
  } else if (step == COLOR_MODE_STEP) {
    read(light.node, light.endpoint, 768, 8,
        [](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
          auto *item = find(node, path.mEndpointId);
          uint8_t mode = 0;
          if (item && data && data->Get(mode) == CHIP_NO_ERROR) item->colorMode = mode;
        });
  }
}

void refresh(const Peer &peer, bool verify = false) {
  auto found = std::make_shared<std::vector<uint16_t>>();
  const bool sent = read(peer.node, 0xffff, 6, 0,
      [found, peer](uint64_t node, const auto &path, TLVReader *data, const StatusIB &) {
        bool on = false;
        if (!data || data->Get(on) != CHIP_NO_ERROR) return;
        found->push_back(path.mEndpointId);
        auto *light = find(node, path.mEndpointId);
        if (light) {
          light->on = on;
          if (light->tunable && std::none_of(detailJobs.begin(), detailJobs.end(),
                  [node, &path](const DetailJob &job) {
                    return job.light.node == node && job.light.endpoint == path.mEndpointId;
                  })) {
            detailJobs.push_back({*light, peer.bridge, 2, true});
          }
          return;
        }
        PanelLight newLight{node, path.mEndpointId, on, false, {}};
        newLight.room = savedRoom(node, path.mEndpointId);
        snprintf(newLight.name, sizeof(newLight.name), "Lamp %u", path.mEndpointId);
        lights.push_back(newLight);
        detailJobs.push_back({newLight, peer.bridge, 0});
      },
      [found, peer, verify](uint64_t, const auto &, const auto &) {
        if (!found->empty()) {
          lights.erase(std::remove_if(lights.begin(), lights.end(), [&](const PanelLight &item) {
            return item.node == peer.node &&
                   std::find(found->begin(), found->end(), item.endpoint) == found->end();
          }), lights.end());
        }
        if (!verify) return;
        pending = 0;
        if (found->empty()) {
          statusText = "Gekoppeld, geen lamp gevonden";
          return;
        }
        peers.push_back(peer);
        if (store.putBytes("peers", peers.data(), peers.size() * sizeof(Peer)) !=
            peers.size() * sizeof(Peer)) {
          statusText = "Koppeling werkt, opslaan mislukt";
          return;
        }
        statusText = "Gekoppeld en lampen uitgelezen";
      },
      [verify](void *, const auto &, CHIP_ERROR) {
        if (verify) {
          pending = 0;
          statusText = "Gekoppeld, uitlezen mislukt";
        }
      });
  if (!sent && verify) {
    pending = 0;
    statusText = "Uitlezen kon niet starten";
  }
}

void setPower(const PanelLight &light, bool on) {
  send_invoke_cluster_command(light.node, light.endpoint, 6, on ? 1 : 0, nullptr);
}
}  // namespace

void lightingBegin() {
  store.begin("panel-lighting", false);
  const size_t roomBytes = store.getBytesLength("rooms");
  if (roomBytes && roomBytes % sizeof(RoomAssignment) == 0 &&
      roomBytes <= MAX_ROOM_ASSIGNMENTS * sizeof(RoomAssignment)) {
    roomAssignments.resize(roomBytes / sizeof(RoomAssignment));
    if (store.getBytes("rooms", roomAssignments.data(), roomBytes) != roomBytes)
      roomAssignments.clear();
  }
  const size_t bytes = store.getBytesLength("peers");
  if (bytes && bytes % sizeof(Peer) == 0 && bytes <= 32 * sizeof(Peer)) {
    peers.resize(bytes / sizeof(Peer));
    if (store.getBytes("peers", peers.data(), bytes) != bytes) peers.clear();
  }
#ifdef PANEL_LEGACY_MATTER_PEERS
  if (peers.empty()) peers = PANEL_LEGACY_MATTER_PEERS;
#endif
  if (esp_matter::start([](const chip::DeviceLayer::ChipDeviceEvent *, intptr_t) {}) != ESP_OK) {
    statusText = "Matter starten mislukt";
    return;
  }
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  chip::DeviceLayer::ConnectivityMgr().SetWiFiStationMode(
      chip::DeviceLayer::ConnectivityManager::kWiFiStationMode_ApplicationControlled);
  auto &controller = matter_controller_client::get_instance();
  controller.init(112233, 1, 5580);
  if (controller.setup_commissioner() != ESP_OK) {
    statusText = "Matter-controller starten mislukt";
    return;
  }
  pairing_command_callbacks_t callbacks{};
  callbacks.pase_callback = [](CHIP_ERROR error) {
    if (error == CHIP_NO_ERROR) return;
    pending = 0;
    statusText = "Geen verbinding. Controleer de code en het koppelvenster.";
  };
  callbacks.commissioning_success_callback = [](chip::ScopedNodeId node) {
    if (node.GetNodeId() == pending) refresh({pending, pendingBridge}, true);
  };
  callbacks.commissioning_failure_callback = [](chip::ScopedNodeId, CHIP_ERROR error,
      chip::Controller::CommissioningStage,
      std::optional<chip::Credentials::AttestationVerificationResult>) {
    pending = 0;
    statusText = error == CHIP_ERROR_FABRIC_EXISTS ? "Apparaat is al gekoppeld" : "Koppeling mislukt";
  };
  pairing_command::get_instance().set_callbacks(callbacks);
  ready = true;
}

void lightingLoop() {
  if (millis() - lastRefresh >= 10000) lightingRefresh();
  if (!ready || millis() - lastDetail < 250) return;
  lastDetail = millis();
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  if (detailJobs.empty()) return;
  auto &job = detailJobs.front();
  readDetails(job.light, job.bridge, job.step);
  if (job.step == COLOR_MODE_STEP) {
    detailJobs.erase(detailJobs.begin());
  } else if (job.whiteStateOnly || (job.bridge && job.step == 6)) {
    job.step = COLOR_MODE_STEP;
  } else {
    ++job.step;
  }
}

void lightingRefresh() {
  lastRefresh = millis();
  if (!ready || WiFi.status() != WL_CONNECTED) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  for (const auto &peer : peers) refresh(peer);
}

size_t lightingSnapshot(PanelLight *output, size_t capacity) {
  if (!ready) return 0;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  const size_t count = std::min(capacity, lights.size());
  std::copy_n(lights.begin(), count, output);
  return count;
}

void lightingPair(const char *code, bool bridge) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  if (pending) return;
  if (WiFi.status() != WL_CONNECTED) {
    statusText = "Verbind eerst met wifi";
    return;
  }
  if (peers.size() >= 32) {
    statusText = "Maximum aantal gekoppelde apparaten bereikt";
    return;
  }
  char digits[22]{};
  size_t count = 0;
  for (; *code; ++code) {
    if (*code == '-' || *code == ' ') continue;
    if (*code < '0' || *code > '9' || count == sizeof(digits) - 1) {
      statusText = "Ongeldige koppelcode";
      return;
    }
    digits[count++] = *code;
  }
  chip::SetupPayload payload;
  if ((count != 11 && count != 21) ||
      chip::ManualSetupPayloadParser(digits).populatePayload(payload) != CHIP_NO_ERROR) {
    statusText = "Ongeldige koppelcode";
    return;
  }
  pending = esp_random();
  if (pending < 65536) pending += 65536;
  pendingBridge = bridge;
  statusText = "Bezig met koppelen en verifiëren...";
  if (pairing_command::pairing_code(pending, digits) != ESP_OK) {
    pending = 0;
    statusText = "Koppeling kon niet starten";
  }
}

const char *lightingPairStatus() {
  if (!ready) return statusText;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  return statusText;
}

void lightingPower(const PanelLight &light, bool on) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  setPower(light, on);
  lastRefresh = millis() - 9000;
}

void lightingAll(bool on) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  for (const auto &light : lights) setPower(light, on);
  lastRefresh = millis() - 9000;
}

RoomPower lightingRoomPower(LightRoom room) {
  if (!ready) return RoomPower::Empty;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  bool on = false;
  bool off = false;
  for (const auto &light : lights) {
    if (resolvedRoom(light) != room) continue;
    if (light.on) on = true;
    else off = true;
  }
  if (on && off) return RoomPower::Mixed;
  if (on) return RoomPower::On;
  if (off) return RoomPower::Off;
  return RoomPower::Empty;
}

void lightingToggleRoom(LightRoom room) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  const bool turnOn = std::none_of(lights.begin(), lights.end(), [room](const PanelLight &light) {
    return light.on && resolvedRoom(light) == room;
  });
  for (const auto &light : lights) {
    if (resolvedRoom(light) == room && light.on != turnOn) setPower(light, turnOn);
  }
  lastRefresh = millis() - 9000;
}

bool lightingSetRoom(const PanelLight &light, LightRoom room) {
  if (!ready || room > LightRoom::None) return false;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  auto *item = find(light.node, light.endpoint);
  if (!item) return false;

  auto next = roomAssignments;
  auto entry = std::find_if(next.begin(), next.end(), [&](const RoomAssignment &assignment) {
    return assignment.node == light.node && assignment.endpoint == light.endpoint;
  });
  if (room == LightRoom::Automatic) {
    if (entry != next.end()) next.erase(entry);
  } else if (entry != next.end()) {
    entry->room = room;
  } else {
    if (next.size() >= MAX_ROOM_ASSIGNMENTS) return false;
    next.push_back({light.node, light.endpoint, room});
  }
  const size_t bytes = next.size() * sizeof(RoomAssignment);
  const bool saved = bytes ? store.putBytes("rooms", next.data(), bytes) == bytes
                           : !store.isKey("rooms") || store.remove("rooms");
  if (!saved) return false;
  roomAssignments.swap(next);
  item->room = room;
  return true;
}

namespace {
unsigned warmestWhite(const PanelLight &light) {
  return light.warmest ? light.warmest : 454;
}

unsigned coolestWhite(const PanelLight &light) {
  // Start at 4000 K where supported.
  return std::min(warmestWhite(light), std::max<unsigned>(250, light.coolest));
}
}

int lightingWhiteWarmth(const PanelLight &light) {
  if (!light.tunable || !light.temperature ||
      (light.colorMode >= 0 && light.colorMode != WHITE_COLOR_MODE)) return -1;
  const unsigned high = warmestWhite(light);
  const unsigned low = coolestWhite(light);
  if (high <= low) return -1;
  const unsigned current = std::min(high, std::max<unsigned>(low, light.temperature));
  return ((current - low) * 100 + (high - low) / 2) / (high - low);
}

namespace {
void setTemperature(const PanelLight &light, unsigned warmth) {
  if (!light.tunable) return;
  const unsigned high = warmestWhite(light);
  const unsigned low = coolestWhite(light);
  const unsigned target = low + (high - low) * std::min(warmth, 100U) / 100;
  char payload[96];
  snprintf(payload, sizeof(payload), "{\"0:U16\":%u,\"1:U16\":5,\"2:U8\":1,\"3:U8\":1}", target);
  if (send_invoke_cluster_command(light.node, light.endpoint, 768, 10, payload) == ESP_OK) {
    if (auto *cached = find(light.node, light.endpoint)) {
      cached->temperature = target;
      cached->colorMode = WHITE_COLOR_MODE;
    }
  }
}
}

void lightingWarmth(bool evening) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  for (const auto &light : lights) {
    if (evening && light.xyColor) {
      send_invoke_cluster_command(light.node, light.endpoint, 768, 7,
                                  "{\"0:U16\":29032,\"1:U16\":32600,\"2:U16\":5,\"3:U8\":1,\"4:U8\":1}");
    } else {
      setTemperature(light, evening ? 100 : 0);
    }
  }
}

void lightingTemperatureAll(unsigned warmth) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  for (const auto &light : lights) setTemperature(light, warmth);
}

void lightingTemperature(const PanelLight &light, unsigned warmth) {
  if (!ready) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  setTemperature(light, warmth);
}

void lightingBrightness(const PanelLight &light, unsigned percent) {
  if (!ready || !light.dimmable) return;
  esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);
  char payload[96];
  const unsigned level = 1 + (std::min(percent, 100U) * 253) / 100;
  snprintf(payload, sizeof(payload), "{\"0:U8\":%u,\"1:U16\":5,\"2:U8\":1,\"3:U8\":1}", level);
  if (send_invoke_cluster_command(light.node, light.endpoint, 8, 0, payload) == ESP_OK)
    if (auto *cached = find(light.node, light.endpoint)) cached->level = level;
}
