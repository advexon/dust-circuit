"""Index authoring media outside Unreal packages and generated distributions."""
import csv
import hashlib
import os
from pathlib import Path

# Keep documentation and engine builds outside the production-source count.
SKIP_DIRS = {
    '.git','.playwright-cli','node_modules','output','release','Binaries','Intermediate',
    'DerivedDataCache','Saved','__pycache__','.vs','Platforms','StagedBuilds','Cooked','dist',
}
MEDIA = set('.fbx .obj .mtl .gltf .glb .blend .mesh .bin .dem .r16 .hdr .exr .svg .ico .jpg .jpeg .png .webp .tga .dds .wav .flac .ogg .mp3 .ttf .otf .zip'.split())


def write_source_index(game, docs):
    rows = []
    for base, children, names in os.walk(game):
        children[:] = [d for d in children if d not in SKIP_DIRS]
        for name in names:
            path = Path(base) / name
            path_rel = path.relative_to(game)
            media = path.suffix.lower() in MEDIA
            source_bank = path_rel.parts[0] == 'assets'
            if not (media or source_bank):
                continue
            if 'Content' in path_rel.parts and 'unreal' in path_rel.parts:
                continue
            group = path_rel.parts[1] if source_bank else '/'.join(path_rel.parts[:-1])
            if source_bank and group == 'weapon-art':
                action, reason = 'IMPROVE', 'Editable legacy equipment reference. Coordinate silhouette and finish with the competition fleet.'
            elif source_bank and group == 'briefing':
                action, reason = 'IMPROVE', 'Briefing reference. Recheck terrain and landmarks against the cooked district.'
            else:
                action, reason = 'KEEP', 'Retain the reproducible source, attribution, artwork or authoring reference.'
            h = hashlib.sha256()
            with path.open('rb') as source:
                for data in iter(lambda: source.read(1 << 20), b''):
                    h.update(data)
            rows.append((path_rel.as_posix(), group, path.suffix.lower(), action, reason, path.stat().st_size, h.hexdigest()))
    with (docs/'ASSET_SOURCE_FILES.csv').open('w', encoding='utf-8', newline='') as output:
        writer = csv.writer(output)
        writer.writerow(['source_path','family','file_type','action','rationale','bytes','sha256'])
        writer.writerows(sorted(rows))
    return len(rows)
