#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/mm.h>
#define BUFFER_ORDER 2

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
static bool not_found = true;
static void *virt_addr;
static uint32_t io_addr = 0;

static int driver(void);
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

static int driver(void){
  peripheral_device rtl;
  rtl.bus = 0; rtl.device = 0; rtl.func = 0;

  peripheral_device dev;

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
    return -ENODEV;
  }

  //enable DMA for NIC.
  //upper 16 bits => status register => type is R/W1C => Read/Write-1-to-Clear.
  uint32_t setBusMaster = ((readConfigReg(&rtl, 0x4) & 0xFFFF)| 0x0005);
  writeToConfigReg(&rtl, 0x4, setBusMaster);

  //get i/o base address from BAR0
  io_addr = readConfigReg(&rtl, 0x10) & (~0x3);

  //software reset => disable transmitter, receiver, reinit FIFOs, reset buffer pointer.
  outb(0x10, io_addr + 0x37);
  while ((inb(io_addr + 0x37) & 0x10) != 0) {//add code to handle amount of retries.
  }
  pr_info("Reset succesful.");

  //setup rx buffer - currently 16kb; order 2. Only 12 kb is needed so free 4th page?
  //ZONE_DMA32 - only first 4GB of RAM.
  struct page* pg_struct = alloc_pages(GFP_DMA32, BUFFER_ORDER);
  if (!pg_struct){return -ENOMEM;}
  virt_addr = page_address(pg_struct);
  phys_addr_t phys_addr = virt_to_phys(virt_addr);
  outl((u32)phys_addr, io_addr+0x30);

  //IRQ config -> Sys ERR, TERR, TOK, RERR, ROK enabled
  outw(0x802F,io_addr+0x3C);
  //RCR:-
  outl(0x080F| (1 << 7), io_addr + 0x44); // Bit 0 here => Accept all packets (turn off after testing?)

  //enable rx and tx.
  outb(0x0C, io_addr+0x37);
  return 0;
}

static int __init rtl8139_test_init(void)
{
  int ret = driver();
  if (ret) pr_info("RTL8139 module loaded\n");

  return ret;
}

static void __exit rtl8139_test_exit(void)
{
  if (!not_found && io_addr) {
		outb(0x00, io_addr + 0x37);
		outw(0x0000, io_addr + 0x3C);
	}
  free_pages((unsigned long) virt_addr, BUFFER_ORDER);
  pr_info("RTL8139 module unloaded.\n");
}

module_init(rtl8139_test_init);
module_exit(rtl8139_test_exit);
