#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/mm.h>
#include <linux/interrupt.h>
#define BUFFER_ORDER 2
#define ISR_ROK (1U << 0)
#define ISR_RER (1U << 1)
#define ISR_TOK (1U << 2)
#define ISR_TER (1U << 3)
#define ISR_SERR (1U << 15)
#define ISR_IRQ (ISR_ROK | ISR_RER | ISR_TOK | ISR_TER | ISR_SERR)
#define TSD0 0x10U
#define TSD_OWN (1U << 13)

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
static uint8_t irq_line = 0;
static uint64_t sys_seq = 0;
static uint64_t nic_seq = 0;

static uint32_t readConfigReg(const peripheral_device*,uint8_t offset);
static irqreturn_t irq_handler(int irq, void *dev_id);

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

__init static int init(void){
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
      pr_info("Found at %02x:%02x.%x\n", dev.bus, dev.device, dev.func);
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
  //IRQ line
  irq_line = readConfigReg(&rtl, 0x3C) & (0xFF);

  //software reset => disable transmitter, receiver, reinit FIFOs, reset buffer pointer.
  outb(0x10, io_addr + 0x37);
  while ((inb(io_addr + 0x37) & 0x10) != 0) {//add code to handle amount of retries.
  }
  pr_info("Reset succesful.\n");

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

  int ret = request_irq(irq_line, irq_handler, IRQF_SHARED, "rtl_8139", &rtl);
  return ret;
}

static irqreturn_t irq_handler(int irq, void *dev_id){
  uint16_t ISR= inw(io_addr + 0x3E);

  uint16_t handled = ISR & ISR_IRQ;
    if (!handled)
        return IRQ_NONE; 

    //W1C to reset bit.
    outw(handled, io_addr + 0x3E);

    if (handled & ISR_SERR) {
      pr_err("rtl8139: PCI System Error.\n");
    }
    if (handled & (ISR_RER | ISR_TER)) {
      pr_err("rtl8139: Error during Transmit/Receive.\n");
      //report collision count?
    }
    if (handled & ISR_TOK) {
      while (sys_seq < nic_seq) {
        u32 slot = sys_seq % 4;
        u32 tsd = inl(io_addr + TSD0 + slot * 4);

        if (!(tsd & TSD_OWN)) 
          break;

        sys_seq++;
      }
    }
    if (handled & ISR_ROK) {
      //drain rx ring buffer.
    }

  return IRQ_HANDLED;
}
//report collision count?
int tx_dma(){
  return 0;
}

static int __init rtl8139_test_init(void)
{
  int ret = init();
  if (!ret) pr_info("RTL8139 module loaded\n");

  return ret;
}

static void __exit rtl8139_test_exit(void)
{
  if (!not_found && io_addr) {
		outb(0x00, io_addr + 0x37);
		outw(0x0000, io_addr + 0x3C);
	}

  //anything else to undo?
  free_pages((unsigned long) virt_addr, BUFFER_ORDER);
  pr_info("RTL8139 module unloaded.\n");
}

module_init(rtl8139_test_init);
module_exit(rtl8139_test_exit);
