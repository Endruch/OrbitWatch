#pragma once
typedef int esp_err_t; typedef int gpio_num_t; typedef void*i2c_master_bus_handle_t; typedef void*i2c_master_dev_handle_t;
#define ESP_OK 0
#define ESP_ERR_TIMEOUT 1
struct i2c_master_bus_config_t{int i2c_port;gpio_num_t sda_io_num,scl_io_num;int clk_source,glitch_ignore_cnt;struct{int enable_internal_pullup;}flags;};
struct i2c_device_config_t{int dev_addr_length,device_address,scl_speed_hz;};
enum{I2C_NUM_0,I2C_CLK_SRC_DEFAULT,I2C_ADDR_BIT_LEN_7};
inline int i2c_new_master_bus(void*,void**){return 0;} inline int i2c_master_bus_add_device(void*,void*,void**h){*h=(void*)1;return 0;}
inline int i2c_master_bus_rm_device(i2c_master_dev_handle_t){return 0;}
inline int i2c_master_bus_reset(void*){return 0;} inline uint8_t i2c_regs[512]; inline int i2c_master_transmit_receive(void*,void*r,int,uint8_t*b,int n,int){memcpy(b,i2c_regs+*(uint8_t*)r,n);return 0;} inline int i2c_master_transmit(void*,void*,int,int){return 0;}
