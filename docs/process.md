# How the game's files were understood

## 1. Searching blind

The game ships its data in five very large files, with no file names inside. The first attempt was to look for things that *seemed* like models and textures: runs of numbers that could be points in space, or blocks with the size of a texture.

That found pieces of the diner, but not which ones belonged together. It also gave wrong numbers. The diner was first counted as 44,152 triangles in 879 meshes. The real scene turned out to have 8,455 triangles in 110 meshes.

## 2. Finding the order

Comparing many blocks showed how the data is organized:

- There are 1,161 banks. Each one holds things that are loaded together.
- Every object in a bank has a type and a number: texture, mesh, skeleton, animation, camera and so on.
- Objects refer to each other by that type and number.

From then on there was no need to search for loose pieces: open a bank and follow the references.

## 3. Doing it for the whole game

With the layout known, the same reader could go through everything:

| Resource | Read correctly |
|---|---|
| Locations | 115 of 121 |
| Animations | 9,753 of 9,789 |
| Cutscene timelines | 3,593 of 3,600 |

Small overview pictures of each location, looked at one by one, told which was the diner, the park or an apartment.

## 4. Checking on the real console

Each step was drawn in an emulator first and then on the handheld, because an emulator says nothing about the speed of the Mali-400.

## What comes next

The banks don't say which chapter uses them. The game's own scripts do: they decide which bank to open, who appears and which camera to use. The playable chapter is being built that way, with a new engine that follows the original scripts instead of recreating the scenes by hand. Where the data alone doesn't explain a rule, the behaviour of the original program is studied and then written again from scratch.
