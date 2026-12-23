#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>

MODULE_LICENSE("Dual MIT/GPL");
MODULE_AUTHOR("Shreyas Kamalapuram");
MODULE_DESCRIPTION("Bare-metal RTL8139 PCI Test");


static int __init rtl8139_test_init(void)
{

  //uint32_t config_address = 
  pr_info("RTL8139 module loaded\n");
  return 0;

}

static void __exit rtl8139_test_exit(void)
{
  pr_info("RTL8139 module unloaded.\n");
}

module_init(rtl8139_test_init);
module_exit(rtl8139_test_exit);
