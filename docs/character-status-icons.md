# Character status icon assets

The SDL presentation layer loads the original Province clothing-status icon
atlas from:

`Game/Content/Images/CharacterStatuses/character_statuses.png`

The atlas is a 4-column by 3-row grid of 32x32 transparent PNG tiles. The
catalog maps stable logical IDs from `character_statuses.json` to atlas cells,
creates renderer-owned textures lazily, and caches each resolved tile.

The current atlas contains the original Province clothing pictograms for dirty
clothing, casual, evening, jeans, office, sundress, school, skirt, sportswear,
swimwear, and waitress outfits. Statuses without a suitable migrated icon keep
the diagnostic fallback glyph until an appropriate asset is supplied.

PNG decoding is provided by SDL_image in the SDL platform adapter. Gameplay
and the JSON content loader only exchange logical icon IDs and do not depend on
SDL. The converted atlas surface and renderer-owned textures are released before
the SDL renderer is shut down.
