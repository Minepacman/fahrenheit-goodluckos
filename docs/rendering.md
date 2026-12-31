# Rendering notes for the Mali-400 (lima)

Things learned while drawing these scenes on an Allwinner A33 with OpenGL ES 2.0. "Measured" means measured on the console.

## Keep each draw call's vertices together

This mattered most. The cost of an indexed draw seems to depend on the range between its lowest and highest vertex, not on how many vertices it really uses.

Grouping meshes by texture looked like an obvious win, but the groups ended up jumping all over one shared vertex table. In one view of the large apartment, with the same triangles (measured):

| | Frames per second | GPU time |
|---|---|---|
| Meshes as they come | 50.9 | 15.1 ms |
| Grouped, scattered vertices | 27.6 | 26.4 ms |

The fix is to give every group its own consecutive vertices, even if some have to be repeated.

## Do the lighting in the vertex shader

A fragment shader that only multiplies the texture by a colour took GPU time from 15.1 to 12.0 ms (measured).

## Draw near things first

Sorting opaque groups from near to far went from 15.1 to 12.9 ms (measured). In a software simulation, sorting by the centre of the bounding box worked better than by its nearest point, because walls surround the camera.

## Count draw calls

About 300 draw calls took around 17 ms of CPU time (measured), roughly 0.045 ms each.

## Skinning on the CPU

Characters are skinned on the CPU with NEON and written in the same vertex format as the room, so the whole scene uses one shader.
