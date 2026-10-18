// Adapted from fearkov/zakuro shared_font.rs; MIT license in FONT_LICENSE.
//! a stand-in for the console's shared font.

/// where the font block a title is handed starts, past the status word and
/// the rest of the block header.
pub const FONT_OFFSET: u32 = 0x80;

/// section offsets inside a BCFNT point at the section's *body*, past its
/// magic and size, and are absolute addresses in the block as mapped.
const SECTION_BODY: u32 = 8;

/// the glyph sheet's shape, one cell per character, in a single sheet.
const CELL_WIDTH: u8 = 24;
const CELL_HEIGHT: u8 = 24;
/// how much each source bitmap pixel is enlarged.
const GLYPH_SCALE: u16 = 3;
/// horizontal advance per character, the source glyphs leave a column or
/// two of their eight blank, so the cell width would space text out.
const CHARACTER_WIDTH: u8 = 21;
/// cells sit a pixel apart on the sheet, which is where a font's renderer
/// looks for each glyph.
const CELL_STRIDE_X: u16 = CELL_WIDTH as u16 + 1;
const CELL_STRIDE_Y: u16 = CELL_HEIGHT as u16 + 1;
const SHEET_WIDTH: u16 = 256;
const SHEET_HEIGHT: u16 = 256;
/// 4-bit alpha, the format a real shared font's sheets use.
const SHEET_FORMAT_A4: u16 = 11;

/// characters the map covers, printable ASCII.
const CODE_BEGIN: u16 = 0x20;
const CODE_END: u16 = 0x7E;

/// builds the font block, laid out for being mapped at base.
pub fn build(base: u32) -> Vec<u8> {
    let glyphs = (CODE_END - CODE_BEGIN + 1) as u32;
    let sheet_size = SHEET_WIDTH as u32 * SHEET_HEIGHT as u32 / 2; // 4 bits per pixel

    // sizes first, so every section can be given the address of the next.
    const CFNT_SIZE: u32 = 0x14;
    const FINF_SIZE: u32 = 0x20;
    const TGLP_HEADER_SIZE: u32 = 0x20;
    const CMAP_HEADER_SIZE: u32 = 0x14;
    const CWDH_HEADER_SIZE: u32 = 0x10;

    let finf_at = FONT_OFFSET + CFNT_SIZE;
    let tglp_at = finf_at + FINF_SIZE;
    let sheet_at = tglp_at + TGLP_HEADER_SIZE;
    let cwdh_at = sheet_at + sheet_size;
    let cwdh_size = CWDH_HEADER_SIZE + align_up(glyphs * 3, 4);
    let cmap_at = cwdh_at + cwdh_size;
    // direct mapping needs one word of payload, the index the range starts at.
    let cmap_size = CMAP_HEADER_SIZE + 4;
    let total = cmap_at + cmap_size;

    let mut out = vec![0u8; total as usize];

    // the status word a title polls before it touches anything else, the
    // region's font, the standard one, and how big the font is, which some
    // titles read to tell the font from a resource of their own
    put32(&mut out, 0x00, 2);
    put32(&mut out, 0x04, 1);
    put32(&mut out, 0x08, total - FONT_OFFSET);

    // the file header, CFNU rather than CFNT as the console keeps the font,
    // its pointers already absolute, which the SDK takes as it is instead
    // of turning offsets into pointers a second time
    write_magic(&mut out, FONT_OFFSET, b"CFNU");
    put16(&mut out, FONT_OFFSET + 4, 0xFEFF); // little endian
    put16(&mut out, FONT_OFFSET + 6, CFNT_SIZE as u16);
    put32(&mut out, FONT_OFFSET + 8, 0x0300_0000); // version
    put32(&mut out, FONT_OFFSET + 12, total - FONT_OFFSET);
    put32(&mut out, FONT_OFFSET + 16, 4); // FINF, TGLP, CWDH, CMAP

    // FINF, the font's metrics, and where the other sections are.
    write_magic(&mut out, finf_at, b"FINF");
    put32(&mut out, finf_at + 4, FINF_SIZE);
    out[finf_at as usize + 8] = 1; // glyph-sheet font
    out[finf_at as usize + 9] = CELL_HEIGHT + 1; // line feed
    put16(&mut out, finf_at + 10, 0); // index used for unmapped characters
    out[finf_at as usize + 12] = 0; // default left spacing
    out[finf_at as usize + 13] = CELL_WIDTH; // default glyph width
    out[finf_at as usize + 14] = CHARACTER_WIDTH; // default character width
    out[finf_at as usize + 15] = 1; // UTF-16
    put32(&mut out, finf_at + 16, base + tglp_at + SECTION_BODY);
    put32(&mut out, finf_at + 20, base + cwdh_at + SECTION_BODY);
    put32(&mut out, finf_at + 24, base + cmap_at + SECTION_BODY);
    out[finf_at as usize + 28] = CELL_HEIGHT;
    out[finf_at as usize + 29] = CELL_WIDTH;
    out[finf_at as usize + 30] = CELL_HEIGHT - GLYPH_SCALE as u8; // ascent

    // TGLP, the sheet the glyph images live in.
    write_magic(&mut out, tglp_at, b"TGLP");
    put32(&mut out, tglp_at + 4, TGLP_HEADER_SIZE + sheet_size);
    out[tglp_at as usize + 8] = CELL_WIDTH;
    out[tglp_at as usize + 9] = CELL_HEIGHT;
    out[tglp_at as usize + 10] = CELL_HEIGHT - GLYPH_SCALE as u8; // baseline
    out[tglp_at as usize + 11] = CELL_WIDTH; // widest character
    put32(&mut out, tglp_at + 12, sheet_size);
    put16(&mut out, tglp_at + 16, 1); // one sheet
    put16(&mut out, tglp_at + 18, SHEET_FORMAT_A4);
    put16(&mut out, tglp_at + 20, SHEET_WIDTH / CELL_STRIDE_X);
    put16(&mut out, tglp_at + 22, SHEET_HEIGHT / CELL_STRIDE_Y);
    put16(&mut out, tglp_at + 24, SHEET_WIDTH);
    put16(&mut out, tglp_at + 26, SHEET_HEIGHT);
    put32(&mut out, tglp_at + 28, base + sheet_at);
    draw_glyph_sheet(&mut out, sheet_at);

    // CWDH, how wide each glyph is. The font is monospaced, so all equal.
    write_magic(&mut out, cwdh_at, b"CWDH");
    put32(&mut out, cwdh_at + 4, cwdh_size);
    put16(&mut out, cwdh_at + 8, 0);
    put16(&mut out, cwdh_at + 10, (glyphs - 1) as u16);
    put32(&mut out, cwdh_at + 12, 0); // no further width sections
    for glyph in 0..glyphs {
        let at = (cwdh_at + CWDH_HEADER_SIZE + glyph * 3) as usize;
        out[at] = 0; // left spacing
        out[at + 1] = CELL_WIDTH; // glyph width
        out[at + 2] = CHARACTER_WIDTH; // character width
    }

    // CMAP, which glyph each character uses. One direct range is enough.
    write_magic(&mut out, cmap_at, b"CMAP");
    put32(&mut out, cmap_at + 4, cmap_size);
    put16(&mut out, cmap_at + 8, CODE_BEGIN);
    put16(&mut out, cmap_at + 10, CODE_END);
    put16(&mut out, cmap_at + 12, 0); // direct mapping
    put16(&mut out, cmap_at + 14, 0);
    put32(&mut out, cmap_at + 16, 0); // no further maps
    put16(&mut out, cmap_at + 20, 0); // first glyph index of the range

    out
}

fn draw_glyph_sheet(out: &mut [u8], sheet_at: u32) {
    use super::font_glyphs::GLYPHS;

    let columns = SHEET_WIDTH / CELL_STRIDE_X;
    for (index, glyph) in GLYPHS.iter().enumerate() {
        // past the line that starts each cell
        let cell_x = (index as u16 % columns) * CELL_STRIDE_X + 1;
        let cell_y = (index as u16 / columns) * CELL_STRIDE_Y + 1;

        for (row, bits) in glyph.iter().enumerate() {
            for column in 0..8u16 {
                if bits >> (7 - column) & 1 == 0 {
                    continue;
                }
                for dy in 0..GLYPH_SCALE {
                    for dx in 0..GLYPH_SCALE {
                        let x = cell_x + column * GLYPH_SCALE + dx;
                        let y = cell_y + row as u16 * GLYPH_SCALE + dy;
                        let texel = morton_index(x as u32, y as u32, SHEET_WIDTH as u32);
                        // two 4-bit texels per byte, low nibble first.
                        let at = (sheet_at + texel / 2) as usize;
                        if at < out.len() {
                            out[at] |= if texel.is_multiple_of(2) { 0x0F } else { 0xF0 };
                        }
                    }
                }
            }
        }
    }
}

/// index of a texel in a PICA-tiled image, 8x8 tiles in raster order, and a
/// Z-order curve inside each tile.
fn morton_index(x: u32, y: u32, width: u32) -> u32 {
    let (tile_x, tile_y) = (x / 8, y / 8);
    let (px, py) = (x % 8, y % 8);
    let mut inside = 0;
    for bit in 0..3 {
        inside |= ((px >> bit) & 1) << (2 * bit);
        inside |= ((py >> bit) & 1) << (2 * bit + 1);
    }
    (tile_y * (width / 8) + tile_x) * 64 + inside
}

fn write_magic(out: &mut [u8], at: u32, magic: &[u8; 4]) {
    out[at as usize..at as usize + 4].copy_from_slice(magic);
}

fn put32(out: &mut [u8], at: u32, value: u32) {
    out[at as usize..at as usize + 4].copy_from_slice(&value.to_le_bytes());
}

fn put16(out: &mut [u8], at: u32, value: u16) {
    out[at as usize..at as usize + 2].copy_from_slice(&value.to_le_bytes());
}

fn align_up(value: u32, align: u32) -> u32 {
    value.div_ceil(align) * align
}
#[cfg(test)] mod tests {
    use super::*;
    #[test] fn native_font_has_loaded_header_absolute_sections_and_atlas(){
        let base=0x1a002000;let bytes=build(base);
        let word=|at:usize|u32::from_le_bytes(bytes[at..at+4].try_into().unwrap());
        assert_eq!(word(0),2);assert_eq!(&bytes[0x80..0x84],b"CFNU");
        for offset in [0xa4,0xa8,0xac] {let pointer=word(offset);assert!((base..base+bytes.len() as u32).contains(&pointer));}
        assert!(bytes[0xd4..0x80d4].iter().any(|&value|value!=0));
    }
}
