#ifdef MANTA_BLE

#include "tag_ble.h"

#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <cstring>

namespace {
constexpr char kServiceUuid[] = "9a7ec300-1d3f-4d19-8b31-d2d3117acf60";
constexpr char kPresenceUuid[] = "9a7ec301-1d3f-4d19-8b31-d2d3117acf60";

// The whole snapshot fits in an indication at the default ATT MTU.
struct Snapshot {
    uint8_t bytes[20] = {};
};

struct Subscription {
    esp_gatt_if_t interfaceId = ESP_GATT_IF_NONE;
    uint16_t connectionId = 0;
    uint32_t generation = 0;
    bool enabled = false;
};

QueueHandle_t changes = nullptr;
TaskHandle_t sender = nullptr;
BLECharacteristic* presence = nullptr;
BLE2902* configuration = nullptr;
portMUX_TYPE stateLock = portMUX_INITIALIZER_UNLOCKED;
Snapshot latest;
Subscription subscription;
uint32_t revision = 0;

Subscription currentSubscription()
{
    portENTER_CRITICAL(&stateLock);
    const auto current = subscription;
    portEXIT_CRITICAL(&stateLock);
    return current;
}

class PresenceCallbacks : public BLECharacteristicCallbacks {
    void onRead(BLECharacteristic* characteristic) override
    {
        portENTER_CRITICAL(&stateLock);
        auto snapshot = latest;
        portEXIT_CRITICAL(&stateLock);
        // Arduino's BLE characteristic value is read and written on the GATT task only.
        characteristic->setValue(snapshot.bytes, sizeof(snapshot.bytes));
    }
};

PresenceCallbacks presenceCallbacks;

void handleGattEvent(esp_gatts_cb_event_t event, esp_gatt_if_t interfaceId,
                     esp_ble_gatts_cb_param_t* data)
{
    switch (event) {
        case ESP_GATTS_CONNECT_EVT:
        case ESP_GATTS_DISCONNECT_EVT: {
            portENTER_CRITICAL(&stateLock);
            subscription.enabled = false;
            ++subscription.generation;
            portEXIT_CRITICAL(&stateLock);
            if (event == ESP_GATTS_DISCONNECT_EVT) {
                xTaskNotifyGive(sender);
                BLEDevice::startAdvertising();
            }
            break;
        }
        case ESP_GATTS_WRITE_EVT:
            if (data->write.handle == configuration->getHandle() && !data->write.is_prep &&
                data->write.len == 2) {
                portENTER_CRITICAL(&stateLock);
                subscription.interfaceId = interfaceId;
                subscription.connectionId = data->write.conn_id;
                subscription.enabled = (data->write.value[0] & 0x02) != 0;
                portEXIT_CRITICAL(&stateLock);
            }
            break;
        case ESP_GATTS_CONF_EVT:
            if (data->conf.conn_id == currentSubscription().connectionId) {
                xTaskNotifyGive(sender);
            }
            break;
        default:
            break;
    }
}

void sendChanges(void*)
{
    Snapshot snapshot;
    while (true) {
        xQueueReceive(changes, &snapshot, portMAX_DELAY);
        ulTaskNotifyTake(pdTRUE, 0);
        const auto link = currentSubscription();
        if (!link.enabled) {
            continue;
        }
        const auto result = esp_ble_gatts_send_indicate(link.interfaceId, link.connectionId,
            presence->getHandle(), sizeof(snapshot.bytes), snapshot.bytes, true);
        if (result == ESP_OK && ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) != 0) {
            continue;
        }
        // A stalled indication must release the link so Android can reconnect and read latest.
        if (currentSubscription().generation == link.generation) {
            esp_ble_gatts_close(link.interfaceId, link.connectionId);
        }
    }
}
}

void startTagBle()
{
    changes = xQueueCreate(16, sizeof(Snapshot));
    if (changes == nullptr) {
        return;
    }
    BLEDevice::init("Manta NFC Reader");
    auto* server = BLEDevice::createServer();
    auto* service = server->createService(kServiceUuid);
    presence = service->createCharacteristic(kPresenceUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_INDICATE);
    presence->setCallbacks(&presenceCallbacks);
    configuration = new BLE2902();
    presence->addDescriptor(configuration);
    service->start();

    if (xTaskCreate(sendChanges, "tag BLE", 4096, nullptr, 1, &sender) != pdPASS) {
        vQueueDelete(changes);
        changes = nullptr;
        return;
    }
    BLEDevice::setCustomGattsHandler(handleGattEvent);
    auto* advertising = BLEDevice::getAdvertising();
    BLEAdvertisementData advertisement;
    advertisement.setFlags(ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT);
    advertisement.setCompleteServices(BLEUUID(kServiceUuid));
    advertising->setAdvertisementData(advertisement);
    BLEAdvertisementData scanResponse;
    scanResponse.setName("Manta NFC Reader");
    advertising->setScanResponseData(scanResponse);
    advertising->start();
}

void publishBlePresence(const uint8_t* typeA, uint8_t typeALength,
                        const uint8_t* jewel, uint8_t jewelLength)
{
    if (changes == nullptr) {
        return;
    }
    Snapshot snapshot;
    ++revision;
    for (unsigned i = 0; i < 4; ++i) {
        snapshot.bytes[i] = static_cast<uint8_t>(revision >> (8 * i));
    }
    snapshot.bytes[4] = typeALength;
    std::memcpy(snapshot.bytes + 5, typeA, typeALength);
    snapshot.bytes[15] = jewelLength;
    std::memcpy(snapshot.bytes + 16, jewel, jewelLength);

    portENTER_CRITICAL(&stateLock);
    latest = snapshot;
    portEXIT_CRITICAL(&stateLock);

    // Keep NFC polling independent of a slow link. A new complete snapshot can
    // restore presence even when an intermediate transition had to be dropped.
    if (xQueueSend(changes, &snapshot, 0) != pdTRUE) {
        Snapshot oldest;
        xQueueReceive(changes, &oldest, 0);
        xQueueSend(changes, &snapshot, 0);
    }
}

#endif
