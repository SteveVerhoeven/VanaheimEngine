# Opt-in local DX11 adapter provenance

Set `VANAHEIM_DX11_ADAPTER_REPORT=1` before starting Vanir normally. Launch from a fresh, writable package working directory so the process's new `dx11-adapter-provenance-<pid>.json` stays with any same-session captures. Unset the variable afterward. No file is written by default.

The report relates the initial and final DX11 driver requests and fallback decision to the DXGI descriptor of the D3D11 device actually created. `hardware` requires a successful hardware request and a non-software descriptor; `software` requires a successful device with the DXGI software flag. A failed/missing/contradictory observation is `unknown`, never hardware. The renderer's existing fallback behavior is unchanged.

A confirmed hardware report can contain its local adapter model description; do not post this file publicly without reviewing it. No device ID, serial, LUID, SSID or driver version is collected. `driver_version` remains null. A report is an observation of device creation, not a frame trace, attestation, physical performance measurement, or user acceptance. Record the exact package identity, process ID, viewport, driver from a matched trusted source, and same-process CSV separately if capturing a baseline. Do not mix unknown or software results into physical data.
