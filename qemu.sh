#! /bin/env bash

OVMF_CODE=./vendor/ovmf/OVMF_CODE.4m.fd # firmware image
OVMF_VARS=./vendor/ovmf/OVMF_VARS.4m.fd # firmware variables

# original source https://www.reddit.com/r/osdev/s/9CfQaN4ZuA
qemu-system-x86_64 \
        -nodefaults \
        -vga virtio \
        -machine q35,accel=kvm:tcg \
        -m 1024M \
        -drive if=pflash,unit=0,format=raw,readonly=on,file=$OVMF_CODE \
        -drive if=pflash,unit=1,format=raw,file=$OVMF_VARS \
        -drive format=raw,file=fat:rw:build \
        -nic user,model=virtio-net-pci \
        -d trace:ahci_*,trace:ide_*,int \
        -trace "memory_region_ops_write" \
        -serial stdio \
        -D qemu.log \
        -monitor vc \
