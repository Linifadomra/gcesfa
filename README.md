## GCESFA - GameCube Endian Swapper for Assets


### Architecture

This combines 2 layers:

1. Siphon - Asset Extraction
Gets game assets onto your disc in big endian format
2. EFSA - Endian Swapping
Using readers coded here, we automatically swap & replace asset files

### Overrides

There's also an override / extension system:

* Does your game have a specific, propietary format this doesn't cover? Add a new one specific to your port.
* Does the reader here somehow conflict specifically for your game? Use the override system.
* Are we missing a common format? Feel free to add it here!

When adding GCESFA to your own project, ensure that our registrations ALWAYS run before yours... or nothing will actually be overwritten!
