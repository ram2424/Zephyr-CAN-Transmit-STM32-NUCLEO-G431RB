/*
 * Copyright (c) 2025 Juraj Lieskovský
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));
static uint32_t received_count = 0;

// Callback for received CAN messages from Arduino
void can_rx_callback(const struct device *dev, struct can_frame *frame, void *user_data)
{
    received_count++;
    printk("\n*** RECEIVED CAN MESSAGE #%u ***\n", received_count);
    printk("ID=0x%03X, DLC=%d, Data: ", frame->id, frame->dlc);
    for (int i = 0; i < frame->dlc; i++) {
        printk("%02X ", frame->data[i]);
    }
    
    // Decode the counter value (little-endian)
    if (frame->dlc >= 4) {
        uint32_t counter_value = sys_get_le32(frame->data);
        printk("(Counter: %u)", counter_value);
    }
    printk("\n");
}

int main(void) {
    printk("\n=== Zephyr CAN Receiver Debug Test ===\n");
    
    if (!device_is_ready(can_dev)) {
        printk("ERROR: CAN device not ready\n");
        return 0;
    }
    printk("CAN device ready\n");

    // Print CAN timing information for debugging
    const struct can_timing *min_timing = can_get_timing_min(can_dev);
    const struct can_timing *max_timing = can_get_timing_max(can_dev);
    if (min_timing && max_timing) {
        printk("CAN timing ranges:\n");
        printk("  Min - prescaler: %d, phase_seg1: %d, phase_seg2: %d, sjw: %d\n",
               min_timing->prescaler, min_timing->phase_seg1, min_timing->phase_seg2, min_timing->sjw);
        printk("  Max - prescaler: %d, phase_seg1: %d, phase_seg2: %d, sjw: %d\n",
               max_timing->prescaler, max_timing->phase_seg1, max_timing->phase_seg2, max_timing->sjw);
    }

    // Set up CAN filter to receive messages from Arduino (ID 0x123)
    struct can_filter filter = {
        .id = 0x123,
        .mask = CAN_STD_ID_MASK,  // Exact match for 0x123
        .flags = 0,  // Standard frame
    };
    
    int filter_id = can_add_rx_filter(can_dev, can_rx_callback, NULL, &filter);
    if (filter_id < 0) {
        printk("ERROR: Failed to add RX filter [%d]\n", filter_id);
        return 0;
    }
    printk("RX filter added successfully for ID 0x123 (filter ID: %d)\n", filter_id);

    int ret = can_start(can_dev);
    if (ret != 0) {
        printk("ERROR: Starting CAN controller failed [%d]\n", ret);
        return 0;
    }
    printk("CAN controller started successfully\n");

    // Check initial CAN state
    enum can_state state;
    struct can_bus_err_cnt err_cnt;
    ret = can_get_state(can_dev, &state, &err_cnt);
    if (ret == 0) {
        printk("Initial CAN State: %d, TX Errors: %d, RX Errors: %d\n",
               state, err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
    }

    printk("=== Waiting for CAN messages from Arduino ===\n");
    printk("Listening for messages with ID 0x123...\n");

    uint32_t status_counter = 0;
    while (1) {
        // Print periodic status
        if (status_counter % 500 == 0) {  // Every ~5 seconds (10ms * 500)
            printk("Still listening... (received %u messages so far)\n", received_count);
            
            // Check CAN state periodically
            ret = can_get_state(can_dev, &state, &err_cnt);
            if (ret == 0) {
                printk("CAN State: %d, TX Errors: %d, RX Errors: %d\n",
                       state, err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
            }
        }
        
        status_counter++;
        k_sleep(K_MSEC(10));  // Short sleep for responsive reception
    }
}