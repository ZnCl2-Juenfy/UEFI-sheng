# Experimental CPU feedback for 12 GiB sheng

Only `UEFI-sheng-12gb-feedback-test.img` uses this interface. The Windows boot path requests one reserved 4 KiB page at `0xA3FFFF000`, immediately below the existing 128 MiB SGVR area. If allocation fails the SSDT is skipped. This trial keeps the DDR test settings. It does not enable AMU or change clocks, thermal policy or the SM8550Perf driver.

`firmware/generate.py` builds `SHNGPMU1` from the device tree. Each processor has four SystemMemory registers in its own 64-byte slot. The nominal value is an experimental peak rating, not a measured sustained speed. Desired performance is ignored and the limited flag has no thermal input. Feedback remains zero until the experimental driver binds to `ACPI\SHNG0010` and collects valid samples. Check boot logs, resource assignments and Windows processor power events before considering driver installation.

The optional ARM64 KMDF driver measures short active windows while the display is on. The two cumulative counters are written separately and may be read across updates. Sparse samples can perturb idle residency and power consumption. Windows acceptance, standby behavior and the Task Manager reading require on-device validation.

For offline testing, run `verify.ps1` with `-Uefi` pointing to this repository, `-Python` and `-Iasl` pointing to the executables, `-LLVM` pointing to the llvm-mingw bin directory, `-Kits` pointing to the WDK 10.0.26100.0 root and `-VC` pointing to the ARM64 MSVC 14.44 toolset directory. Outputs in `out/` are unsigned. The tests neither install the driver nor write firmware.
