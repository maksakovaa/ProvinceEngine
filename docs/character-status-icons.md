# Character status icon assets

The SDL presentation layer resolves a status icon ID to:

`Game/Content/Images/CharacterStatuses/<icon-id>.bmp`

The current catalog accepts only simple ASCII IDs containing letters, digits,
underscores, and hyphens. Path separators and traversal components are rejected.

Use 32x32 BMP images with alpha transparency for the status column. The overlay
scales the texture into its configured icon bounds. Textures are loaded lazily,
cached for the lifetime of the SDL renderer, and destroyed before the renderer
is shut down.

Missing or unreadable files do not stop the game. The overlay retains its
diagnostic fallback glyph until the corresponding image is added. This keeps
content metadata usable while the art assets are migrated.

The content metadata remains independent of SDL: `character_statuses.json`
contains logical icon IDs only. The SDL texture catalog is the platform adapter
that resolves those IDs to renderer-owned textures.
