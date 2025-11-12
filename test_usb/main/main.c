#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_err.h"
#include "tinyusb.h"
#include "class/hid/hid_device.h"


// 1. 定义 USB 设备描述符（包含 VID 和 PID）
static const tusb_desc_device_t hid_device_descriptor = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,  // USB 2.0 协议
    .bDeviceClass       = TUSB_CLASS_MISC,  // 复合设备类（默认）
    .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,  // 端点0最大包大小（默认64）
    .idVendor           = 0x17EF,  // 厂商ID（VID=17EF，联想）
    .idProduct          = 0xA07F,  // 产品ID（PID=A07F）
    .bcdDevice          = 0x0100,  // 设备版本号（1.0.0）
    .iManufacturer      = 0x01,    // 厂商字符串索引（对应字符串描述符中的索引1）
    .iProduct           = 0x02,    // 产品字符串索引（对应索引2）
    .iSerialNumber      = 0x03,    // 序列号字符串索引（对应索引3）
    .bNumConfigurations = 0x01     // 配置数量（1个）
};

// 2. Microsoft OS 2.0 描述符（声明GUID，保持不变）
#define MS_OS_20_DESC_LEN 0x4E
static const uint8_t ms_os_20_descriptor[] = {
    0x00, 0x00,                   // 长度（小端）
    0x01, 0x00,                   // 版本 (0x0100 = 1.0)
    0x04, 0x00,                   // 类型 (0x0004 = 扩展属性)
    0x01,                         // 总长度（低字节）
    0x00,                         // 总长度（高字节）
    0x00, 0x00, 0x00,             // 保留

    // 设备接口属性
    0x05, 0x00,                   // 项长度 (5字节头部 + 后续数据)
    0x01,                         // 项类型 (0x01 = 接口属性)
    0x03,                         // 接口编号 (MI_03)
    0x00,                         // 保留
    0x24, 0x00,                   // 数据长度 (36字节)

    // GUID: {4d1e55b2-f16f-11cf-88cb-001111000030}
    0xB2, 0x55, 0x1E, 0x4D,       // 数据1 (b2 55 1e 4d)
    0x6F, 0xF1,                   // 数据2 (6f f1)
    0xCF, 0x11,                   // 数据3 (cf 11)
    0x88, 0xCB, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30  // 数据4
};

// 3. HID 报告描述符（包含 Col03 集合信息，保持不变）
const uint8_t hid_report_descriptor[] = {
    HID_USAGE_PAGE(HID_USAGE_PAGE_GENERIC),
    HID_USAGE(HID_USAGE_GENERIC_MOUSE),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
        // 关联 Col03 字符串（索引5）
        HID_USAGE_PAGE(HID_USAGE_PAGE_STRING),
        HID_USAGE_MIN(0x05),  // 引用字符串索引5（Col03）
        HID_SET_REPORT_SIZE(8),
        HID_SET_REPORT_COUNT(1),
        HID_OUTPUT(Data,Var,Abs),
        
        TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(HID_ITF_PROTOCOL_MOUSE)),
    HID_COLLECTION_END
};

// 4. 字符串描述符（包含 Col03，保持不变）
const char* hid_string_descriptor[6] = {
    (char[]){0x09, 0x04},     // 0: 语言（英语，0x0409）
    "Lenovo",                 // 1: 厂商名称（对应设备描述符的 iManufacturer=0x01）
    "Lenovo HID Device",      // 2: 产品名称（对应 iProduct=0x02）
    "SN123456",               // 3: 序列号（对应 iSerialNumber=0x03）
    "HID Interface MI_03",    // 4: 接口描述
    "Col03"                   // 5: 集合信息（Col03）
};

// 5. 配置描述符（接口编号 MI_03，保持不变）
static const uint8_t hid_configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUSB_DESC_TOTAL_LEN + MS_OS_20_DESC_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_HID_DESCRIPTOR(3, 4, false, sizeof(hid_report_descriptor), 0x81, 16, 10),  // 接口编号3（MI_03）
    // 追加 Microsoft OS 2.0 描述符
    0x00, 0x00, 0x00, 0x00  // 占位，实际会被 ms_os_20_descriptor 替换
};

/********* 回调函数（关联描述符）*********/

// 提供设备描述符（关键：返回自定义的含 VID/PID 的描述符）
uint8_t const* tud_descriptor_device_cb(void) {
    return (uint8_t const*)&hid_device_descriptor;
}

// 提供 Microsoft OS 2.0 描述符
uint8_t const* tud_descriptor_device_qualifier_cb(void) {
    return ms_os_20_descriptor;
}

// 提供配置描述符
uint8_t const* tud_descriptor_configuration_cb(uint8_t index) {
    (void)index; // 仅一个配置，忽略索引
    return hid_configuration_descriptor;
}

// 提供字符串描述符
const char* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid; // 忽略语言ID，默认英语
    if (index < 6) {
        return hid_string_descriptor[index];
    }
    return NULL;
}

/********* 主函数（初始化 TinyUSB）*********/

void app_main(void)
{
    const tinyusb_config_t tucfg = {
        .device_descriptor = &hid_device_descriptor,  // 关联设备描述符（含 VID/PID）
        .external_phy = false,
        .string_descriptor = hid_string_descriptor,
        .string_descriptor_count = 6,
        #if (TUD_OPT_HIGH_SPEED)
        .fs_configuration_descriptor = hid_configuration_descriptor,
        .hs_configuration_descriptor = hid_configuration_descriptor,
        .qualifier_descriptor = ms_os_20_descriptor,
        #else
        .configuration_descriptor = hid_configuration_descriptor,
        #endif
    };

    esp_err_t result = tinyusb_driver_install(&tucfg);
    if (result != ESP_OK) {
        printf("TinyUSB 安装失败: %d\n", result);
        esp_restart();
    }

    // 模拟鼠标移动（示例逻辑）
    int8_t move_dis = 5; // 移动距离
    const uint16_t steps = 50; // 步数
    const int step_delay = 20; // 步间延迟（ms）
    uint16_t n;

    while (true)
    {
        if (tud_mounted()) { // 等待 USB 主机连接
            // 正向移动
            for (n = 0; n < steps; n++) {
                tud_hid_mouse_report(
                    HID_ITF_PROTOCOL_MOUSE,
                    0, // 按键（无）
                    move_dis, // X 方向
                    move_dis, // Y 方向
                    0, // 滚轮
                    0  // 侧键
                );
                vTaskDelay(pdMS_TO_TICKS(step_delay));
            }
            vTaskDelay(pdMS_TO_TICKS(800));

            // 反向移动
            for (n = 0; n < steps; n++) {
                tud_hid_mouse_report(
                    HID_ITF_PROTOCOL_MOUSE,
                    0,
                    -move_dis,
                    -move_dis,
                    0,
                    0
                );
                vTaskDelay(pdMS_TO_TICKS(step_delay));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(2500));
    }
}