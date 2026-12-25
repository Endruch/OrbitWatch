#pragma once
#include <cstdint>
typedef int spi_device_handle_t; struct spi_transaction_t{uint16_t cmd;uint64_t addr;size_t length;uint32_t flags;const void*tx_buffer;uint8_t tx_data[4];};
#define SPI_TRANS_USE_TXDATA 1
#define SPI_TRANS_MODE_QIO 2
#define ESP_OK 0
struct spi_bus_config_t{int mosi_io_num,miso_io_num,quadwp_io_num,quadhd_io_num,sclk_io_num,data4_io_num,data5_io_num,data6_io_num,data7_io_num,max_transfer_sz,flags;};
struct spi_device_interface_config_t{int command_bits,address_bits,mode,spics_io_num,flags,clock_speed_hz,queue_size;void(*pre_cb)(spi_transaction_t*);void(*post_cb)(spi_transaction_t*);};
enum{SPICOMMON_BUSFLAG_MASTER,SPICOMMON_BUSFLAG_QUAD,SPI_DEVICE_HALFDUPLEX,SPI2_HOST,SPI_DMA_CH_AUTO};
inline int spi_bus_initialize(int,void*,int){return 0;} inline int spi_bus_add_device(int,void*,int*){return 0;} inline int spi_device_get_actual_freq(int,int*k){*k=0;return 0;}
int spi_device_polling_transmit(int,spi_transaction_t*); int spi_device_queue_trans(int,spi_transaction_t*,uint32_t); inline int spi_device_get_trans_result(int,spi_transaction_t**,uint32_t){return 0;}
