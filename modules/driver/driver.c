#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>

MODULE_LICENSE("Dual MIT/GPL");
MODULE_AUTHOR("Shreyas Kamalapuram");
MODULE_DESCRIPTION("Bare-metal RTL8139 PCI Test");

typedef struct {
  uint8_t bus: 8;
  uint8_t device: 5;
  uint8_t func: 3;
} peripheral_device;

static const int RTL_VENDOR_ID = 0x10EC;
static const int RTL_DEVICE_ID = 0x8139;

static void driver(void);
static uint32_t readConfigReg(const peripheral_device*,uint8_t offset);

static uint32_t readConfigReg(const peripheral_device* dev, uint8_t offset){
  //00000000-bus(8)-dev(5)-func(3)-offset(8)
  uint32_t dword = 0;
  uint32_t bdf_triplet = (1U << 31) | (dev->bus << 16) | (dev->device << 11) | (dev->func << 8);
  uint32_t port_addr = bdf_triplet|offset;
  outl(port_addr, 0xCF8);
  dword = inl(0xCFC);
  return dword;
}

static void writeToConfigReg(const peripheral_device* dev, uint8_t offset, uint32_t value){
  //00000000-bus(8)-dev(5)-func(3)-offset(8)
  uint32_t bdf_triplet = (1U << 31) | (dev->bus << 16) | (dev->device << 11) | (dev->func << 8);
  uint32_t port_addr = bdf_triplet|offset;
  outl(port_addr, 0xCF8);
  outl(value,0xCFC);
  return;
}


static void driver(void){
  peripheral_device rtl;
  rtl.bus = 0; rtl.device = 0; rtl.func = 0;

  peripheral_device dev;
  bool not_found = true;

  //common offset for device and vendor id.
  const int main_offset = 0;
  uint32_t addr = 0;
  while(not_found){
    dev.func = (addr >> 8) & 0x07;
    dev.device = (addr >> 11) & 0x1F;
    dev.bus = (addr >> 16) & 0xFF;

    uint32_t first_dword = readConfigReg(&dev, main_offset);
    uint16_t VID = first_dword & 0xFFFF;
    uint16_t DID = first_dword >> 16;

    if (VID == RTL_VENDOR_ID && DID == RTL_DEVICE_ID){
      pr_info("Found at %02x:%02x.%x", dev.bus, dev.device, dev.func);
      rtl.bus = dev.bus;
      rtl.device = dev.device;
      rtl.func = dev.func;
      not_found = false;
      break;
    }
    if (addr == 0x00FFFF00){
      break;
    }
    addr+=256;
  }

  if (not_found){
    pr_info("RTL8139 Not Found");
  }

  //enable DMA for NIC.
  //register type is R/W1C => Read/Write-1-to-Clear.
  uint32_t setBusMaster = ((readConfigReg(&rtl, 0x4) & 0xFFFF)| 0x0004);
  writeToConfigReg(&rtl, 0x4, setBusMaster);

  //get i/o base address from BAR0
  uint32_t io_addr = readConfigReg(&rtl, 0x10);

  //software reset => disable transmitter, receiver, reinit FIFOs, reset buffer pointer.
  outb(0x10, io_addr + 0x37);
  while ((inb(io_addr + 0x37) & 0x10) != 0) {}
  //reset succesful.

}

static int __init rtl8139_test_init(void)
{
  driver();
  pr_info("RTL8139 module loaded\n");
  return 0;
}

static void __exit rtl8139_test_exit(void)
{
  pr_info("RTL8139 module unloaded.\n");
}

//export driver func?
module_init(rtl8139_test_init);
module_exit(rtl8139_test_exit);
