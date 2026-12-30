#include "zigbee.hpp"
#include "debug.hpp"
#include "led.hpp"
#include "pers_mem.hpp"
#include "servomotor.hpp"

#include <esp_zigbee_core.h>
#include <zcl/esp_zigbee_zcl_power_config.h>
#include <zcl/esp_zigbee_zcl_binary_input.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <type_traits>

namespace zigbee {

#define ZB_RETRY_DELAY_MS   5000

std::atomic<bool> connected = false;

static char modelName[] = { 0x09, 'C', 'A', 'M', '-', 'M', 'O', 'U', 'N', 'T' };
static char manufacturerName[] = { 0x06, 'C', 'U', 'S', 'T', 'O', 'M'};

template<typename T>
struct ZbAttr
{
    uint16_t    cluster;
    uint16_t    attr;
    const char* name;
};

static constexpr ZbAttr<uint16_t> ATTR_POSITION {
    ESP_ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL,
    ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID,
    "position"
};

class ZbLockGuard
{
public:
    ZbLockGuard()  : m_locked(esp_zb_lock_acquire(portMAX_DELAY)) {}
    ~ZbLockGuard() { if (m_locked) esp_zb_lock_release(); }
    explicit operator bool() const { return m_locked; }

    ZbLockGuard(const ZbLockGuard&) = delete;
    ZbLockGuard& operator=(const ZbLockGuard&) = delete;
private:
    bool m_locked;
};

bool isConnected()
{
    return connected.load();
}

esp_zb_cluster_list_t* createMainClusterList()
{
    // BASIC cluster
    static uint8_t appVersion = 1;
    static uint8_t stackVersion = 1;
    static uint8_t hwVersion = 1;

    esp_zb_cluster_list_t *list = esp_zb_zcl_cluster_list_create();

    esp_zb_basic_cluster_cfg_t basic_cfg = { .zcl_version = 3, .power_source = 0x03 };
    esp_zb_attribute_list_t *basic_cluster = esp_zb_basic_cluster_create(&basic_cfg);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_APPLICATION_VERSION_ID, &appVersion);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_STACK_VERSION_ID, &stackVersion);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_HW_VERSION_ID, &hwVersion);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, modelName);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, manufacturerName);
    esp_zb_cluster_list_add_basic_cluster(list, basic_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    // IDENTIFY cluster
    esp_zb_identify_cluster_cfg_t identify_cfg = { .identify_time = 0, };
    esp_zb_attribute_list_t *identify_cluster = esp_zb_identify_cluster_create(&identify_cfg);
    esp_zb_cluster_list_add_identify_cluster(list, identify_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    // ON/OFF cluster
    esp_zb_on_off_cluster_cfg_t on_off_cfg = { .on_off = true };
    esp_zb_attribute_list_t *on_off_cluster = esp_zb_on_off_cluster_create(&on_off_cfg);
    esp_zb_cluster_list_add_on_off_cluster(list, on_off_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    // LEVEL CONTROL cluster
    static uint8_t currentLevel = static_cast<uint8_t>(Memory::GetMemory().Get<uint32_t>(DATA_ROTATION));
    
    esp_zb_level_cluster_cfg_t level_cfg = { .current_level = currentLevel };
    esp_zb_attribute_list_t *level_attr = esp_zb_level_cluster_create(&level_cfg);

    static uint8_t  onLevel = 255; 
    static uint8_t  minLevel = 0;
    static uint8_t  maxLevel = 180;
    static uint16_t remainingTime = 0;
    static uint16_t transTime = 0;
    static uint8_t  options = 0x01; // ExecuteIfOff: accept level commands even if OnOff is off
    static uint8_t  startUpLevel = 255;

    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_REMAINING_TIME_ID, &remainingTime);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_MIN_LEVEL_ID, &minLevel);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_MAX_LEVEL_ID, &maxLevel);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_OPTIONS_ID, &options);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_ON_LEVEL_ID, &onLevel);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_START_UP_CURRENT_LEVEL_ID, &startUpLevel);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_ON_OFF_TRANSITION_TIME_ID, &transTime);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_ON_TRANSITION_TIME_ID, &transTime);
    esp_zb_level_cluster_add_attr(level_attr, ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_OFF_TRANSITION_TIME_ID, &transTime);

    esp_zb_cluster_list_add_level_cluster(list, level_attr, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    return list;
}

template<typename T>
static bool setAndReport(const ZbAttr<T>& a, std::type_identity_t<T> value)
{
    static_assert(std::is_trivially_copyable_v<T>, "ZCL attribute must be a trivially copyable type");

    if (!connected.load())
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "not connected to zigbee, can't report %s", a.name);
        return false;
    }

    ZbLockGuard lock;
    if (!lock)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "zigbee lock failed (%s)", a.name);
        return false;
    }

    esp_zb_zcl_status_t status = esp_zb_zcl_set_attribute_val(
        ZB_EP, a.cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, a.attr, &value, false);
    if (status != ESP_ZB_ZCL_STATUS_SUCCESS)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "set %s locally failed (status: 0x%x)", a.name, status);
        return false;
    }

    esp_zb_zcl_report_attr_cmd_t cmd{};
    cmd.zcl_basic_cmd.dst_addr_u.addr_short = 0x0000; // coordinator
    cmd.zcl_basic_cmd.dst_endpoint = 1;
    cmd.zcl_basic_cmd.src_endpoint = ZB_EP;
    cmd.address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
    cmd.clusterID    = a.cluster;
    cmd.attributeID  = a.attr;
    cmd.direction    = ESP_ZB_ZCL_CMD_DIRECTION_TO_CLI;
    cmd.manuf_specific = 0;

    esp_err_t err = esp_zb_zcl_report_attr_cmd_req(&cmd);
    if (err != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "report %s failed (%s)", a.name, esp_err_to_name(err));
        return false;
    }

    DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "%s report sent", a.name);
    return true;
}

void sendServoPosition(uint32_t value)
{
    if (setAndReport(ATTR_POSITION, std::min<uint32_t>(value, 180)))
    {
        led::Led* led = led::LedHandler::GetInstance().GetLed(led::ZB_LED_PIN);
        if (led)
        {
            led->Request(led::eOperation::blink_1);
        }
    }
}

static void bdb_start_top_level_commissioning_cb(uint8_t mode_mask)
{
    if(esp_zb_bdb_start_top_level_commissioning(mode_mask) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_WARNING, "commissioning failed");
    }
}

extern "C" void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = static_cast<esp_zb_app_signal_type_t>(*p_sg_p);
    switch (sig_type)
    {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "initialize Zigbee stack");
        esp_zb_scheduler_alarm(bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_INITIALIZATION, 1000);
        break;

    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err_status == ESP_OK)
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Deferred driver initialization ...");
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Device started up in%sfactory-reset mode", esp_zb_bdb_is_factory_new() ? " " : " non ");
            if (esp_zb_bdb_is_factory_new())
            {
                DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "start network steering");
                esp_zb_scheduler_alarm(bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, 1000);
            }
            else
            {
                DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "device reconnected");
                connected.store(true);
            }
        }
        else
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_WARNING, "failed to initialize Zigbee stack (status: %s), retrying", esp_err_to_name(err_status));
            connected.store(false);
            esp_zb_scheduler_alarm(bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_INITIALIZATION, ZB_RETRY_DELAY_MS);
        }
        break;

    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err_status == ESP_OK)
        {
            esp_zb_ieee_addr_t extended_pan_id;
            esp_zb_get_extended_pan_id(extended_pan_id);
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "joined network successfully (Extended PAN ID: %02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x, PAN ID: 0x%04hx, Channel:%d, Short Address: 0x%04hx)",
            extended_pan_id[7], extended_pan_id[6], extended_pan_id[5], extended_pan_id[4],
                     extended_pan_id[3], extended_pan_id[2], extended_pan_id[1], extended_pan_id[0],
                    esp_zb_get_pan_id(), esp_zb_get_current_channel(), esp_zb_get_short_address());
            connected.store(true);
        }
        else
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "network steering was not successful (status: %s)", esp_err_to_name(err_status));
            esp_zb_scheduler_alarm(bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, ZB_RETRY_DELAY_MS);
        }
        break;

    case ESP_ZB_ZDO_SIGNAL_LEAVE:
    {
        esp_zb_zdo_signal_leave_params_t *leave_params = (esp_zb_zdo_signal_leave_params_t *)esp_zb_app_signal_get_params(p_sg_p);
        connected.store(false);
        if (leave_params && leave_params->leave_type == ESP_ZB_NWK_LEAVE_TYPE_RESET)
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_WARNING, "device left the network, start network steering");
            esp_zb_scheduler_alarm(bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, ZB_RETRY_DELAY_MS);
        }
        else
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_WARNING, "device left the network, rejoin in progress");
        }
        break;
    }

    default:
        if(sig_type != ESP_ZB_COMMON_SIGNAL_CAN_SLEEP)
        {
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "ZDO signal: %s (0x%x), status: %s", esp_zb_zdo_signal_to_string(sig_type), sig_type, esp_err_to_name(err_status));
        }
        break;
    }
}

extern "C" esp_err_t zbActionHandler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    switch (callback_id)
    {
        case ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID:
        {
            const auto *set_attr_msg = static_cast<const esp_zb_zcl_set_attr_value_message_t *>(message);
            if (!set_attr_msg) {
                DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "Null set_attr_msg");
                break;
            }

            DebugLogger::GetInstance().print(
                DEBUG_ZIGBEE,
                DEBUG_INFO,
                "Attribute 0x%x updated on ep %d, cluster 0x%x by coordinator",
                set_attr_msg->attribute.id,
                set_attr_msg->info.dst_endpoint,
                set_attr_msg->info.cluster
            );

            if (set_attr_msg->info.dst_endpoint == ZB_EP &&
                set_attr_msg->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL &&
                set_attr_msg->attribute.id == ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID &&
                set_attr_msg->attribute.data.value)
            {
                uint8_t level = set_attr_msg->attribute.data.value ? *(uint8_t*)set_attr_msg->attribute.data.value : 0;
                servomotor::ServoMotor::GetInstance().SetTargetAngle(static_cast<uint32_t>(level));
            }
            break;
        }

        case ESP_ZB_CORE_CMD_READ_ATTR_RESP_CB_ID:
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Asked to read attribute");
            break;

        case ESP_ZB_CORE_REPORT_ATTR_CB_ID:
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Attribute successfully reported to coordinator");
            break;

        case ESP_ZB_CORE_IAS_ZONE_ENROLL_RESPONSE_VALUE_CB_ID:
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Enrolling successful");
            break;

        case ESP_ZB_CORE_CMD_DEFAULT_RESP_CB_ID:
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Attribute report successful");
            break;

        default:
            DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Unhandled action (ID:%d)", callback_id);
            break;
    }
    return ESP_OK;
}

esp_err_t initZigbee()
{
    esp_zb_cfg_t cfg{};
    cfg.esp_zb_role = ESP_ZB_DEVICE_TYPE_ROUTER;
    cfg.install_code_policy = false;
    
    esp_zb_init(&cfg);

    return ESP_OK;
}

esp_err_t initDevice()
{
    esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();

    esp_zb_endpoint_config_t ep_config = { .endpoint = ZB_EP, .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
                                           .app_device_id = ESP_ZB_HA_LEVEL_CONTROLLABLE_OUTPUT_DEVICE_ID, .app_device_version = 0 };
    esp_zb_ep_list_add_ep(ep_list, createMainClusterList(), ep_config);

    esp_zb_device_register(ep_list);
    esp_zb_core_action_handler_register(zbActionHandler);
    return ESP_OK;
}

void startFactoryReset()
{
    if (esp_zb_lock_acquire(portMAX_DELAY))
    {
        connected.store(false);
        esp_zb_factory_reset();
        esp_zb_lock_release();
    }
}

void task_zigbee(void*)
{
    DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "Zigbee task started");

    esp_zb_platform_config_t config = {
        .radio_config = { .radio_mode = ZB_RADIO_MODE_NATIVE },
        .host_config = { .host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE },
    };
    if(esp_zb_platform_config(&config) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "ZIGBEE platform config failure");
        vTaskDelete(NULL);
        return;
    }

    if (initZigbee() != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "Zigbee init failed");
        vTaskDelete(NULL);
        return;
    }

    if (initDevice() != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "Zigbee device init failed");
        vTaskDelete(NULL);
        return;
    }

    if(esp_zb_start(false) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_ERROR, "ZIGBEE hasn't started");
        vTaskDelete(NULL);
        return;
    }

    DebugLogger::GetInstance().print(DEBUG_ZIGBEE, DEBUG_INFO, "ZIGBEE start main loop");
    esp_zb_stack_main_loop();

    vTaskDelete(NULL);
}

} // namespace zigbee