# Media resource lifecycle

Media resources are reference-counted by `MediaManager` and owned by the gameplay or presentation scope that requested them.

## Location-owned resources

- The first successful media request made during `onEnter()` becomes the location's Viewport presentation resource. Its type may be image, video, or animation; presentation is not restricted to still images.
- Additional requests remain location-owned resources and are released with the location, but do not replace the first presentation resource.
- A `Location` requests resources through `GameContext::media()` using logical media IDs.
- Every successful request is recorded by that location. Repeated requests are recorded separately because each request acquires one manager reference.
- When a location exits, `onExit()` runs first, then all references acquired by that location are released.
- `WorldService` activates the destination before deactivating the current location. If entry fails, resources acquired by the destination are released and the current location remains active.
- If both locations use the same media ID during a successful transition, the manager's reference count prevents the shared backend resource from being unloaded between the two ownership scopes.

## Viewport-owned resources

`GameApplication::requestImage()` returns an acquired reference. Passing it to `setViewportMedia()` transfers that reference to the application. Replacing the viewport resource releases the previous application-owned reference. The caller must not release a transferred reference.

## Shutdown

Shutdown order is deliberate:

1. Stop the game loop.
2. Deactivate the current location, releasing its resources.
3. Release the application-owned viewport reference.
4. Clear any remaining manager entries, including references not explicitly returned by a client.
5. Clear the SDL backend while the renderer is still alive.
6. Shut down presentation and SDL.

`GameApplication` invokes this sequence from its destructor as a fallback. Explicit shutdown and destructor cleanup are idempotent. `MediaManager` also clears outstanding backend entries in its destructor, so resources are not leaked if a manager is used outside `GameApplication`.

The media manager owns backend references, not the physical lifetime of the SDL renderer. The backend must still be cleared before renderer shutdown.
