# TRT addressing, roles and transports

> Status: **frozen** (address model). Code: `trt-core/core/board/chain_state.h` (TRT-Core),
> `src/trt/core/node.py` (TRT-CLI). Chaining implementation status: `chaining.md`.

## Address model

Users work with TRT addresses only: `trt board info 202`, `trt board hwid 202`, `trt board update 202`.

| Addresses | Board |
|---|---|
| 101, 201, 301, ... (x01) | Standalone board, connected to the host by USB serial |
| 102-109, 202-209, 302-309, ... (x02..x09) | Chained board behind master x01: the board on I2C port *p* gets x01 + *p* |

Example: 201 is the master, 202 is the slave on its port 1, 203 the slave on its port 2.

- **Deterministic:** the same board on the same port always gets the same address (reboot, re-plug). It does not
  depend on discovery order.
- **Unique:** each master hands out only its own block (201 → 202-209, 101 → 102-109).
- **Wire:** the address is the 16-bit BOARD_ID of every frame (static range 0x0001-0x0FFF). No path IDs.
- **Rule for board profiles:** a board connected by USB uses an address ending in 01, so x02-x09 stay free for chained
  boards.
- **Parent** of a chained address follows from it: 202 → 201.

**Hidden inside TRT-Core**, never shown or typed by users: the I2C link address 0x10, the discovery broadcast
BOARD_ID 0xFFFF, port numbers, and the spec's former path IDs (0x1100; TRT_CHAINING_SPEC_v0.1 D-08 is superseded
by this model). The **HWID** (`0010`) identifies the daughter board's function and is never used to derive an
address.

## Runtime role and transport

Every board knows its place in the system (`NodeRuntime`, from `BoardContext::node()`):

| Field | Values | Meaning |
|---|---|---|
| address | 201, 202, ... | The address it answers with (assigned one for a slave, profile one otherwise) |
| role (`RuntimeRole`) | STANDALONE, MASTER, SLAVE | STANDALONE: not part of a chain (default). MASTER: a host talks to it and at least one chained board is assigned below it. SLAVE: assigned an address by its master |
| transport (`TransportType`) | UART, I2C | How the host reaches it: its own serial port, or through its parent's I2C port |
| parent | 201 or none | The master a chained board sits behind |

```text
Address  Role        Transport  Parent
201      MASTER      UART       -        (COM9)
202      SLAVE       I2C        201
101      STANDALONE  UART       -        (COM6)
```

**How it is stored.** Role and transport are not stored as separate variables that could drift. They are derived from
the chain state in `ChainState`:
- whether a host session was seen;
- the assigned address;
- the downstream table.

`assigned address != 0` → SLAVE / I2C, parent derived from the address. Otherwise UART, and MASTER exactly while
the downstream table holds a board. Losing the last chained board turns a master back into STANDALONE.

**On the wire.** `CHAIN_TOPOLOGY` (0x0021, read-only) reports it: role (1), transport (1), address (2), parent (2), then
per occupied port: port (1), assigned address (2), previous address (2). TRT-CLI decodes it with
`trt.core.node.decode_chain_topology` into the same `NodeRuntime`. `BoardSummary` carries role, transport and parent,
and the `Transport` column of `trt boards` / `trt discover` / `trt listen` shows the serial port for UART boards and
`I2C` for chained ones.

## How chaining uses it

| Area | Uses |
|---|---|
| Discovery (implemented) | CLI reads CHAIN_TOPOLOGY from each STM32 board; every `downstream` entry is probed through it and becomes a `BoardSummary` with transport I2C, parent = that board, reached over the parent's port |
| Remote commands (implemented, one hop) | Master: a frame whose BOARD_ID is in its downstream table goes to that port; the reply already carries the chained address. CLI: sends to the parent's serial port with the chained address. No new command set |
| BEAT (implemented) | The master sends a heartbeat in the chained board's name each time it answers the once-per-second presence check over I2C. The CLI shows it as `BEAT` with Transport `I2C 0x10` (`is_chained_address`) |
| Board info | `NodeRuntime` gives the Address / Role / Transport / Parent block |
| Update | `trt board update 202` resolves 202 → parent 201 → port; firmware forwarding over I2C is a later phase |
