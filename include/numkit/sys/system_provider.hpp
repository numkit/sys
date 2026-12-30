// include/numkit/sys/system_provider.hpp
//
// Engine-agnostic OS, hardware bus, process, and network inspection contract.
// Pure L0 interface: zero dependency on numkit/engine, m_lang, or heavy domain libraries.
#pragma once

#include <keel/array.h>
#include <keel/core.h>
#include <keel/env.h>
#include <keel/error.h>
#include <keel/fs.h>
#include <keel/memory.h>
#include <keel/optional.h>
#include <keel/process.h>
#include <keel/ref.h>
#include <keel/result.h>
#include <keel/string.h>
#include <keel/sysinfo.h>

namespace numkit::sys {

struct SysOverview
{
    keel::String osName;
    keel::String osVersion;
    keel::String arch;
    keel::String hostname;
    keel::String cpuBrand;
    keel::String locale;
    keel::u64 uptimeMs = 0;
    keel::u64 totalRamBytes = 0;
    keel::u64 availableRamBytes = 0;
    keel::usize pageSize = 4096;
};

struct PciDevice
{
    keel::u16 domain = 0;
    keel::u8 bus = 0;
    keel::u8 device = 0;
    keel::u8 function = 0;
    keel::u16 vendorId = 0;
    keel::u16 deviceId = 0;
    keel::u8 classCode = 0;
    keel::u8 subclass = 0;
    keel::u8 progIf = 0;
    keel::String name;
    keel::String driver;
};

struct UsbDevice
{
    keel::u16 bus = 0;
    keel::u16 port = 0;
    keel::u16 address = 0;
    keel::u16 vendorId = 0;
    keel::u16 productId = 0;
    keel::u8 deviceClass = 0;
    keel::u32 speedMbps = 0;
    keel::String manufacturer;
    keel::String product;
};

struct GpuAdapter
{
    keel::String name;
    keel::String driver;
    keel::u16 vendorId = 0;
    keel::u16 deviceId = 0;
    keel::u64 vramBytes = 0;
};

struct KernelModule
{
    keel::String name;
    keel::String path;
    keel::u64 baseAddress = 0;
    keel::u64 sizeBytes = 0;
    keel::u32 refCount = 0;
};

struct NetInterface
{
    keel::String name;
    keel::String ipv4;
    keel::String netmask;
    keel::String ipv6;
    keel::String gateway;
    keel::String mac;
    keel::u32 mtu = 0;
    bool up = false;
    bool loopback = false;
    keel::u64 rxBytes = 0;
    keel::u64 txBytes = 0;
};

struct NetSocket
{
    keel::String protocol;
    keel::String localAddr;
    keel::u16 localPort = 0;
    keel::String remoteAddr;
    keel::u16 remotePort = 0;
    keel::String state;
    keel::u64 pid = 0;
};

struct PingResult
{
    keel::String host;
    keel::String resolvedIp;
    keel::u32 transmitted = 0;
    keel::u32 received = 0;
    keel::Array<keel::f64> rttMs;
    keel::f64 minMs = 0.0;
    keel::f64 avgMs = 0.0;
    keel::f64 maxMs = 0.0;
};

class SystemProvider
{
public:
    virtual ~SystemProvider() = default;

    virtual keel::String name() const = 0;
    virtual SysOverview overview(keel::Allocator *alloc = nullptr) = 0;

    virtual keel::CpuTopology cpuTopology() noexcept { return keel::sys_cpu_topology(); }
    virtual keel::CpuFeatures cpuFeatures() noexcept { return keel::sys_cpu_features(); }
    virtual keel::PowerInfo powerInfo() noexcept { return keel::sys_power_info(); }
    virtual keel::Result<keel::Array<keel::EnvEntry>> envVars(keel::Allocator *alloc = nullptr)
    {
        return keel::env_list(alloc);
    }

    virtual keel::Result<keel::Array<keel::MountInfo>> mounts(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<keel::ProcessEntry>> processes(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Error killProcess(keel::u64 pid, bool force = true) noexcept = 0;

    virtual keel::Result<keel::Array<PciDevice>> pciDevices(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<UsbDevice>> usbDevices(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<GpuAdapter>> gpuAdapters(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<KernelModule>> kernelModules(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::String> kernelLog(keel::Allocator *alloc = nullptr) = 0;

    virtual keel::Result<keel::Array<NetInterface>> netInterfaces(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<NetSocket>> netSockets(keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<keel::Array<keel::String>> resolveDns(keel::StringRef host,
                                                               keel::Allocator *alloc = nullptr) = 0;
    virtual keel::Result<PingResult> ping(keel::StringRef host,
                                          keel::u32 count = 4u,
                                          keel::u32 timeoutMs = 1000u,
                                          keel::Allocator *alloc = nullptr) = 0;
};

} // namespace numkit::sys

namespace numkit {
    using sys::SystemProvider;
} // namespace numkit
