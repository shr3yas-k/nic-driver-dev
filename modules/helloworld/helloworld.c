#define pr_fmt(fmt) "%s:%s(): " fmt, KBUILD_MODNAME, __func__

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/pci.h>
#include <linux/netdevice.h>
#include <linux/etherdevice.h>

MODULE_AUTHOR("Shreyas Kamalapuram");
MODULE_DESCRIPTION("RTL8139 PCI Network Driver Skeleton");
MODULE_LICENSE("Dual MIT/GPL");
MODULE_VERSION("0.1");

struct rtl8139_private {
    void __iomem *mmio_addr;
    struct pci_dev *pdev;
};

//table borrowed from linux/drivers/net/ethernet/realtek/8139too.c
static const struct pci_device_id rtl8139_pci_tbl[] = {
    { PCI_DEVICE(0x10ec, 0x8139) },
    { PCI_DEVICE(0x10ec, 0x8138) },
    { PCI_DEVICE(0x1113, 0x1211) },
    { PCI_DEVICE(0x1500, 0x1360) },
    { PCI_DEVICE(0x4033, 0x1360) },
    { PCI_DEVICE(0x1186, 0x1300) },
    { PCI_DEVICE(0x1186, 0x1340) },
    { PCI_DEVICE(0x13d1, 0xab06) },
    { PCI_DEVICE(0x1259, 0xa117) },
    { PCI_DEVICE(0x1259, 0xa11e) },
    { PCI_DEVICE(0x14ea, 0xab06) },
    { PCI_DEVICE(0x14ea, 0xab07) },
    { PCI_DEVICE(0x11db, 0x1234) },
    { PCI_DEVICE(0x1432, 0x9130) },
    { PCI_DEVICE(0x02ac, 0x1012) },
    { PCI_DEVICE(0x018a, 0x0106) },
    { PCI_DEVICE(0x126c, 0x1211) },
    { PCI_DEVICE(0x1743, 0x8139) },
    { PCI_DEVICE(0x021b, 0x8139) },
    { PCI_DEVICE(0x16ec, 0xab06) },
    { }
};
MODULE_DEVICE_TABLE(pci, rtl8139_pci_tbl);

static int rtl8139_open(struct net_device *dev)
{
    netif_start_queue(dev);
    return 0;
}

static int rtl8139_close(struct net_device *dev)
{
    netif_stop_queue(dev);
    return 0;
}

static void rtl8139_get_stats64(struct net_device *dev, struct rtnl_link_stats64 *storage)
{
    memset(storage, 0, sizeof(*storage));
}

static netdev_tx_t rtl8139_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
    dev_kfree_skb(skb);
    return NETDEV_TX_OK;
}

static const struct net_device_ops rtl8139_netdev_ops = {
    .ndo_open        = rtl8139_open,
    .ndo_stop        = rtl8139_close,
    .ndo_get_stats64 = rtl8139_get_stats64,
    .ndo_start_xmit  = rtl8139_start_xmit,
};

/* PCI Probe Callback */
static int rtl8139_init_one(struct pci_dev *pdev, const struct pci_device_id *id)
{
    struct net_device *dev;
    struct rtl8139_private *tp;
    int err;

    err = pci_enable_device(pdev);
    if (err)
        return err;

    dev = alloc_etherdev(sizeof(struct rtl8139_private));
    if (!dev) {
        err = -ENOMEM;
        goto err_disable;
    }

    SET_NETDEV_DEV(dev, &pdev->dev);
    dev->netdev_ops = &rtl8139_netdev_ops;

    eth_hw_addr_random(dev);

    tp = netdev_priv(dev);
    tp->pdev = pdev;

    err = register_netdev(dev);
    if (err)
        goto err_free_netdev;

    pci_set_drvdata(pdev, dev);
    pr_info("RTL8139 driver registered successfully\n");
    return 0;

err_free_netdev:
    free_netdev(dev);
err_disable:
    pci_disable_device(pdev);
    return err;
}

/* PCI Remove Callback */
static void rtl8139_remove_one(struct pci_dev *pdev)
{
    struct net_device *dev = pci_get_drvdata(pdev);

    if (!dev)
        return;

    unregister_netdev(dev);
    free_netdev(dev);
    pci_disable_device(pdev);
    pr_info("RTL8139 driver removed\n");
}

static struct pci_driver rtl8139_driver = {
    .name     = "rtl8139_skel",
    .id_table = rtl8139_pci_tbl,
    .probe    = rtl8139_init_one,
    .remove   = rtl8139_remove_one,
};

static int __init hello_init(void)
{
    pr_info("Initializing RTL8139 module...\n");
    return pci_register_driver(&rtl8139_driver);
}

static void __exit hello_exit(void)
{
    pr_info("Exiting RTL8139 module...\n");
    pci_unregister_driver(&rtl8139_driver);
}

module_init(hello_init);
module_exit(hello_exit);
