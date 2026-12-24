{
  writeShellScriptBin,
  qemu
}:
{
  kernel,
  initramfs,
  memory ? "1G",
}:
writeShellScriptBin "runvm" ''
  sudo ${qemu}/bin/qemu-system-x86_64 \
    -netdev user,id=net0,ipv6=off \
    -device rtl8139,netdev=net0,addr=0x04 \
    -enable-kvm \
    -m ${memory} \
    -kernel ${kernel}/bzImage \
    -initrd ${initramfs}/initrd.gz \
    -nographic -append "console=ttyS0" \
    -s
''

