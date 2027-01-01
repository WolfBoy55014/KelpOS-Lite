//
// Created by wolfboy on 5/1/2026.
//

#ifndef KELPOS_LITE_BLOCK_SERVICE_H
#define KELPOS_LITE_BLOCK_SERVICE_H

#define BLOCK_SERVICE_PID 201

#define BLOCK_SERVICE_MAX_DEVICES 4

#ifndef BLOCK_SERVICE_ACTIVITY_LED
#define BLOCK_SERVICE_ACTIVITY_LED 3 // set to -1 to disable
#endif

#if BLOCK_SERVICE_ACTIVITY_LED >= 0
#define BLOCK_SERVICE_ACTIVITY_LED_ON gpio_put(BLOCK_SERVICE_ACTIVITY_LED, true);
#define BLOCK_SERVICE_ACTIVITY_LED_OFF gpio_put(BLOCK_SERVICE_ACTIVITY_LED, false);
#else
#define BLOCK_SERVICE_ACTIVITY_LED_ON
#define BLOCK_SERVICE_ACTIVITY_LED_OFF
#endif


#define REASON_BLOCK_MOUNT 8975
#define REASON_BLOCK_UNMOUNT 54365
#define REASON_BLOCK_SIZE 24561
#define REASON_BLOCK_COUNT 5678
#define REASON_BLOCK_READ_BYTES 9346
#define REASON_BLOCK_WRITE_BYTES 25675
#define REASON_BLOCK_GET_DRIVER_PID 39487
#define REASON_BLOCK_ERROR 4908

#define KELP_BLOCK_CHECK_FOR_SERVICE_ERROR error = com_check_for_error_blocking(channel_id, &service_error); KELP_RETURN_ON_ERROR(error); KELP_RETURN_ON_ERROR(service_error);
#define KELP_BLOCK_CHECK_FOR_DRIVER_ERROR error = com_check_for_error_blocking(driver_channel_id, &driver_error); KELP_RETURN_ON_ERROR(error); KELP_RETURN_ON_ERROR(driver_error);

#include <stdint.h>

#include "error_codes.h"

typedef struct {
    uint32_t driver_pid;
    uint32_t block_size;
    uint32_t block_count;
    uint32_t size;
} block_device_t;

kelp_error_t kelp_block_mount_device(uint8_t* device_id, uint32_t block_size, uint32_t block_count);

kelp_error_t kelp_block_unmount_device(uint8_t device_id);

kelp_error_t kelp_block_get_block_size(uint8_t device_id, uint32_t* block_size);

kelp_error_t kelp_block_get_block_count(uint8_t device_id, uint32_t* block_count);

kelp_error_t kelp_block_read_bytes(uint8_t device_id, uint8_t* buffer, uint32_t buffer_size, uint32_t *bytes_read, uint32_t start, uint32_t count);

kelp_error_t kelp_block_write_bytes(uint8_t device_id, const uint8_t* buffer, uint32_t buffer_size, uint32_t *bytes_written, uint32_t start, uint32_t count);

void kelp_task_block_service(uint32_t pid, uint32_t* signals, char** argv, uint32_t argc);

#endif //KELPOS_LITE_BLOCK_SERVICE_H