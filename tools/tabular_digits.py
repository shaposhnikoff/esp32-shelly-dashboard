"""Make tabular figures the default digits, so numbers keep their width."""

import sys

from fontTools.ttLib import TTFont


def main(source: str, destination: str) -> None:
    """Map 0-9 to the glyphs of the font's tnum feature and save it as TTF."""
    font = TTFont(source)
    gsub = font["GSUB"].table
    lookups = {
        index
        for record in gsub.FeatureList.FeatureRecord
        if record.FeatureTag == "tnum"
        for index in record.Feature.LookupListIndex
    }
    glyphs: dict[str, str] = {}
    for index in lookups:
        for table in gsub.LookupList.Lookup[index].SubTable:
            glyphs |= getattr(table, "ExtSubTable", table).mapping
    # Subtables can share one mapping, so a digit may already be replaced.
    for cmap in font["cmap"].tables:
        for digit in map(ord, "0123456789"):
            if digit in cmap.cmap:
                cmap.cmap[digit] = glyphs.get(cmap.cmap[digit], cmap.cmap[digit])
    font.flavor = None
    font.save(destination)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
