#pragma once
#include <Arduino.h>
struct EmuSpi;
typedef EmuSpi *spi_device_handle_t;
struct spi_transaction_t {
  uint32_t flags;
  uint16_t cmd;
  uint64_t addr;
  size_t length;
  const void *tx_buffer;
  uint8_t tx_data[4];
};
#define SPI_TRANS_USE_TXDATA 1
#define SPI_TRANS_MODE_QIO 2
struct spi_bus_config_t {
  int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num, data4_io_num, data5_io_num, data6_io_num, data7_io_num, max_transfer_sz, flags;
};
struct spi_device_interface_config_t {
  int command_bits, address_bits, mode, spics_io_num, flags, clock_speed_hz, queue_size;
  void (*pre_cb)(spi_transaction_t *);
  void (*post_cb)(spi_transaction_t *);
};
enum { SPICOMMON_BUSFLAG_MASTER = 1, SPICOMMON_BUSFLAG_QUAD = 2, SPI_DEVICE_HALFDUPLEX = 1, SPI2_HOST = 1, SPI3_HOST, SPI_DMA_CH_AUTO };
inline esp_err_t spi_bus_initialize(int, const spi_bus_config_t *, int) { return ESP_OK; }
esp_err_t spi_bus_add_device(int, const spi_device_interface_config_t *, spi_device_handle_t *);
esp_err_t spi_device_get_actual_freq(spi_device_handle_t, int *);
esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t *);
esp_err_t spi_device_queue_trans(spi_device_handle_t, spi_transaction_t *, TickType_t);
esp_err_t spi_device_get_trans_result(spi_device_handle_t, spi_transaction_t **, TickType_t);
