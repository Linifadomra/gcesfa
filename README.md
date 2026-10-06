# GCESFA - GameCube Endian Swapper for Assets


## Architecture

GCESFA is built off of [ESFA](https://github.com/Linifadomra/esfa), fitted with GameCube-specific formats. GCESFA has both a multi-threaded and single-threaded code path, allowing for insanely speedy endian swap logic.

### Why not swap at runtime?

Two reasons:
* In-code swaps are intrusive changes to the codebase itself. It requires touching infrastructure that would otherwise Just Work™, which isn't ideal for porting legacy games.
* This improves documentation and understanding of each swapped format. Although it takes more work upfront to write an endian swapper (parser + serializer, understanding every field), it keeps things very self-contained, and reusable.

## Overrides

There's an override / extension system:

* Does your game have a specific, propietary format this doesn't cover? Add a new one specific to your port.
* Does the reader here somehow conflict specifically for your game? Use the override system.
* Are we missing a common format? Feel free to add it here!

When adding GCESFA to your own project, ensure that our registrations ALWAYS run before yours... or nothing will actually be overwritten!
