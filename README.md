# pixels

Images of 32-bit pixels for Foundation programs, kept in native memory so that a whole screen can
be compared and copied at the speed of `memcmp` and `memcpy`, and the tile operations a screen
sharing codec is built from.

- `NewSurface` makes an image, all zero; `Load` copies one in from bytes whose rows lie `stride`
  bytes apart, as a captured screen or a mapped buffer lays them out. `Pixels` copies it out,
  row after row with no gap, and `CopyFrom` takes another surface of the same size.
- `ChangedTiles` lists the square tiles in which two surfaces differ and `AllTiles` lists every
  tile, row by row; a tile is named by its column and row, stored as big-endian 16-bit numbers,
  four bytes a tile, which `Tiles.Encoded` returns and `TilesOf` reads back.
- `TileRows` reads out the rows of a run of tiles, tile after tile, and `PutTileRows` writes
  them in. Tiles at the right and bottom edges are cut to the image.

## Use

```
dependency pixels ^0.1.0 registry foundation
```

```foundation
import pixels

fn changes(current pixels.Surface, previous pixels.Surface) u64 {
    const tiles = current.ChangedTiles(previous, 64) else {
        return 0
    }
    tiles.Len()
}
```

## License

MIT OR Apache-2.0.
