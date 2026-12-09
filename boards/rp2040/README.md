# RP2040 Board Family Integration

> Status: **PLANNED** - reserved integration boundary; no RP2040 runtime exists yet (see [../../docs/porting-guide.md](../../docs/porting-guide.md)).


This directory is the integration boundary for RP2040 board variants that run TRT-core.

Integration responsibilities:

1. Implement board interfaces consumed by TRT-core.
2. Provide one or more ITransport adapters.
3. Register capabilities and modules at startup.
4. Bind configuration defaults and persistent storage.
5. Run the non-blocking main loop defined by TRT-core execution model.

TRT-core architecture remains unchanged; only RP2040 adapters and board-specific wiring live here.

