# pixels

Images of 32-bit pixels for Foundation programs, kept in native memory so that a whole screen can
be compared and copied at the speed of `memcmp` and `memcpy`, and the tile operations a screen
sharing codec is built from.

- `NewSurface` makes an image, all zero; `Load` copies one in from bytes whose rows lie `stride`
  bytes apart, as a captured screen or a mapped buffer lays them out. `Pixels` copies it out,
  row after row with no gap, and `CopyFrom` takes another surface of the same size.
- `Fill` paints a rectangle cut to the image, `Clear` zeroes it, and `DrawFitted` puts an image
  into an `Area`, copied as it is when the sizes match and scaled to the nearest pixel otherwise.
  `Strided` copies the image out with rows a given number of bytes apart, as a framebuffer with
  padded rows wants it.
- `SwapRedBlue` turns pixels stored red first into pixels stored blue first and back, and `Crop`
  copies a rectangle out of rows that lie `stride` bytes apart; both work on bytes, as a captured
  buffer holds them.
- `ChangedTiles` lists the square tiles in which two surfaces differ and `AllTiles` lists every
  tile, row by row; a tile is named by its column and row, stored as big-endian 16-bit numbers,
  four bytes a tile, which `Tiles.Encoded` returns and `TilesOf` reads back.
- `TileRows` reads out the rows of a run of tiles, tile after tile, and `PutTileRows` writes
  them in. Tiles at the right and bottom edges are cut to the image.

## Use

```
dependency pixels ^0.1.2 registry foundation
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
