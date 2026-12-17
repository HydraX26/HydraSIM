# HydraSIM v0.9.0 — Virtual PLC connectivity

## Scope and user workflow

1. In HydraPLANT choose File > Open virtual PLC example, Compile, Load online.
2. With the runtime paused, choose Couplings > Load virtual PLC example mappings. Open the PLC task card to see live registers and pending writes.
3. Choose Test command locally, select Sum.X1 and enter 3.5. Repeat for Sum.X2 and enter 4.5. Step once; Sum.Y is 8. This does not require another program or a network listener.
4. Optionally select Start local Modbus TCP server and use port 1502. A virtual PLC or test client on the same host can connect to 127.0.0.1. Start or single-step the plant. No connection to a real plant, real PLC, or software that controls real equipment is intended.
5. Stop the server to discard pending writes. Pause before editing mappings. Save or load a `.hcpl` file via the Couplings menu; reload it explicitly after activating or resetting a runtime.

Example map (all REAL32; two registers per value, high word first):

| Bank | Zero-based address | Symbol | Direction |
|---|---:|---|---|
| Holding | 0 | Sum.X1 | command |
| Holding | 2 | Sum.X2 | command |
| Holding | 4 | Source.Value | command |
| Holding | 6 | Ratio.X1 | command |
| Input | 0 | Sum.Y | feedback |
| Input | 2 | Ratio.Y | feedback |
| Input | 4 | Source.Y | feedback |

Modbus TCP uses the MBAP header, protocol ID 0, length validation, transaction and unit ID echo. Supported function codes 03 (read holding), 04 (read input), 06 (write a complete UInt16 field), 16 (write multiple registers). REAL32 uses IEEE754 single precision and network byte order, high word first. All addresses are protocol zero-based, not 4xxxx/3xxxx display notation. FC16 accepts complete mapped fields only; holes, partial fields, overlapping maps, invalid values and nonfinite numbers are rejected. Enum parameters require UInt16; the GUI uses labels. Read-only params and chart-driven inputs are ineligible. Feedback is an output only. UInt16 feedback must be a nonnegative integral value in range; otherwise the read returns an exception. No implicit scale conversion. A successful Modbus write response means queued, not yet committed. Read holding registers for last accepted values, and input registers for last accepted feedback.

The native `CouplingBank` is transport-independent. `ModbusServer` handles the socket in a separate worker thread. Runtime pulls all pending writes before a cycle, saves previous field values, invokes the existing atomic native step, and publishes accepted values after success. On failure it restores the prior field values, pauses, discards the failed batch, preserves time and accepted feedback, and logs the error. Latest write per field wins before the next cycle. Writes while paused are queued. Single-step applies commands and advances one tick. Existing online manual tuning can change a mapped parameter, and PLC writes may supersede it at the next tick. Coupling mapping is separate from the editable plant document; it resolves against the deployed revision. Successful activation and reset invalidate the mapping and close the listener; failed activation does not. No auto-start or silent remapping. The map can be saved before activation and loaded after it, with symbol and role validation.

## Limitations

One IPv4 loopback listener, one connected client at a time, max 256 mappings, five-second receive/send frame timeout. Local software on the same host may access the listener; no authentication/TLS, no remote connections, no physical PLC detection or safety certification. Disconnect holds last accepted values; pending writes already acknowledged can still apply on the next step. Explicit stop discards pending writes. No watchdog, synchronized PLC scan handshake, OPC UA, or proprietary Siemens adapter. These are future extensions. The socket worker uses bounded polling, and performs no socket I/O in the calculation thread. Runtime and network exchange short mutex-protected buffers. Runtime reads its mapped fields each cycle; no CPU performance claims. Modbus subset is not a certified implementation. Linux test support is for regression only; delivered GUI remains native Windows. MSVC/Win32 acceptance still required.

Protocol reference: Modbus Organization, Modbus Messaging on TCP/IP Implementation Guide V1.0b and Modbus Application Protocol Specification V1.1b3. The implementation is original and uses only system sockets.

## Acceptance checks

`build.cmd` now runs a real loopback TCP test against a generated native VirtualPLC module on Windows, using an ephemeral port to avoid conflicts. Tests check fragmented MBAP, FC03/04/06/16, map validation, command queueing, accepted feedback, failed-batch rollback, recovery, activation and reset invalidation. In HydraPLANT verify PLC task card, mapping dropdowns, local command workflow, listener start/stop, trace and save/load mapping. Existing component library and SDK ABI unchanged.
