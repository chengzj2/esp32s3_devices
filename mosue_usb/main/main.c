#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_err.h"
#include "tinyusb.h"
#include "class/hid/hid_device.h"


// const tusb_desc_device_t device_descriptor = {
//     .bLength            = sizeof(tusb_desc_device_t),
//     .bDescriptorType    = TUSB_DESC_DEVICE,
//     // .bcdUSB             = 0x0200,  // USB 2.0 版本
//     .bDeviceClass       = 0x00,    // 由接口描述符指定设备类
//     .bDeviceSubClass    = 0x00,
//     .bDeviceProtocol    = 0x00,
//     .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,  // 端点0最大包大小（需与TinyUSB配置一致）
//     .idVendor           = 0x17EF,  // 厂商ID（VID），0x303A
//     .idProduct          = 0xA07F,  // 产品ID（PID），0x4002
//     .bcdDevice          = 0x0100,  // 设备版本号（设备ID），格式为BCD码，0x0100表示v1.0.0

//     .iManufacturer      = 1,       // 厂商字符串索引（对应hid_string_descriptor[1]）
//     .iProduct           = 2,       // 产品字符串索引（对应hid_string_descriptor[2]）
//     .iSerialNumber      = 3,       // 序列号字符串索引（对应hid_string_descriptor[3]）
//     .bNumConfigurations = 1        // 配置数量
// };

/************* TinyUSB 描述符 ****************/

#define TUSB_DESC_TOTAL_LEN      (TUD_CONFIG_DESC_LEN + CFG_TUD_HID * TUD_HID_DESC_LEN)

/**
 * @brief HID report descriptor（上报描述符）
 *
 * In this example we implement Keyboard + Mouse HID device,
 * so we must define both report descriptors
 */
const uint8_t hid_report_descriptor[] = {
    // 如果你要模拟键盘，请取消下面的注释
    // TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_ITF_PROTOCOL_KEYBOARD)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(HID_ITF_PROTOCOL_MOUSE))
};

/**
 * @brief String descriptor(字符描述符)
 */
const char* hid_string_descriptor[5] = {
    // array of pointer to string descriptors
    (char[]){0x09, 0x04},     // 0: is supported language is English (0x0409)
    "GuangDong-Fish",         // 1: 生产商
    "Big-Mouse",              // 2: 产品
    "8848",                   // 3: 序列号
    "8848 HID Interface",     // 4: HID 接口名称

};

/**
 * @brief Configuration descriptor
 *
 * This is a simple configuration descriptor that defines 1 configuration and 1 HID interface
 */
static const uint8_t hid_configuration_descriptor[] = {
    // Configuration number, interface count, string index, total length, attribute, power in mA
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUSB_DESC_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),

    // Interface number, string index, boot protocol, report descriptor len, EP In address, size & polling interval
    TUD_HID_DESCRIPTOR(3, 4, false, sizeof(hid_report_descriptor), 0x81, 16, 10),
};

/********* TinyUSB HID 回调函数 ***************/

// Invoked when received GET HID REPORT DESCRIPTOR request
// Application return pointer to descriptor, whose contents must exist long enough for transfer to complete
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    // We use only one interface and one HID report descriptor, so we can ignore parameter 'instance'
    return hid_report_descriptor;
}

// Invoked when received GET_REPORT control request
// Application must fill buffer report's content and return its length.
// Return zero will cause the stack to STALL request
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) reqlen;
    return 0;
}

// Invoked when received SET_REPORT control request or
// received data on OUT endpoint ( Report ID = 0, Type = 0 )
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
}

void app_main(void)
{

    const tinyusb_config_t tucfg ={

            // .device_descriptor = &device_descriptor, // 不需要
            .device_descriptor = NULL, // 不需要
            // .descriptor.device=NULL,
            .external_phy = false,
            // 下面配置字符描述符
            .string_descriptor = hid_string_descriptor,
            .string_descriptor_count = 5, // 数组中元素个数
            // .descriptor.string_count=5
            #if (TUD_OPT_HIGH_SPEED)
            .fs_configuration_descriptor = hid_configuration_descriptor, // HID configuration descriptor for full-speed and high-speed are the same
            .hs_configuration_descriptor = hid_configuration_descriptor,
            .qualifier_descriptor = NULL,
            #else
            .configuration_descriptor = hid_configuration_descriptor,
            // .descriptor.full_speed_config=
    
            #endif // TUD_OPT_HIGH_SPEED
        };

    esp_err_t result = ESP_OK;
    result = tinyusb_driver_install(&tucfg);
    // 检查一下是否初始化成功
    if (result != ESP_OK)
    {
        // ESP_LOGE("tusb", "tusb 初始化失败，主任务退出");F
        // return;
        esp_restart();     // 重启
    }


    int8_t move_dis = 0;        // 每次移动的量
    const uint16_t steps = 0; // 移动多少步
    const int step_delay = 20;  // 每一次移动后的延时
    uint16_t n;

    while (true)
    {
        if (tud_mounted())
        {
            // 正向移动
            for (n = 0; n < steps; n++)
            {
                tud_hid_mouse_report(
                    HID_ITF_PROTOCOL_MOUSE, // 报告ID
                    0,                      // 无任何键按下
                    move_dis,               // X坐标上的移动量
                    move_dis,               // Y坐标上的移动量
                    0,                      // 无垂直滚动
                    0                       // 无水平滚动
                );
                vTaskDelay(pdMS_TO_TICKS(step_delay));
            }
            vTaskDelay(pdMS_TO_TICKS(800));
            // 反向移动
            for (n = 0; n < steps; n++)
            {
                tud_hid_mouse_report(
                    HID_ITF_PROTOCOL_MOUSE,
                    0,
                    -move_dis,
                    -move_dis,
                    0,
                    0);
                vTaskDelay(pdMS_TO_TICKS(step_delay));
            }
        }
        // 等待一段时间
        vTaskDelay(pdMS_TO_TICKS(2500));
    }
    
}
