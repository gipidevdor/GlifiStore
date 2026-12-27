# GlifiStore Icon Composer project

`GlifiStore.icon` is a layered native macOS icon document. It contains the original
GlifiStore folio artwork as four crisp SVG layers and native material settings.
The canvas uses a quiet off-white default background, a graphite dark background,
and a high-contrast monochrome treatment with a white continuous frame.

## Open and use

1. Open `GlifiStore.icon` in Icon Composer to edit the four groups and appearances.
2. The source SVGs use a shared 1024 × 1024 canvas. Keep their canvas and alignment
   when replacing artwork; no rounded mask, blur, glass or shadow is baked into them.
3. For a macOS app, add the `.icon` document to its Xcode target and select
   `GlifiStore` as the app-icon name. This project does not add an application
   target or packaging to the database library.

The `Assets/` directory is part of the native document and must stay with
`icon.json`. Group order in that JSON is front to back: Cobalt frame, Front plane, Middle plane,
Rear plane. The frame includes its upper overhang, spine, shared base and right
return in one continuous shape. Three broad inner planes suggest a folio and
columnar data without literal rows of objects. The numbered SVGs in `layers/`
retain their shared canvas; JSON group order controls occlusion.
All positions remain aligned to the same canvas. Four groups keep the artwork
within the native composition limit. Material and modest neutral shadows are
rendered by Icon Composer; the editable vectors remain flat.

## Verified native exports

The installed Apple renderer, **Icon Composer 27.2, build 143**, decoded the
project and exported all previews with `--platform macOS`, scale 1, and design
generation 27. Default, Dark, Mono, TintedDark, TintedLight, ClearDark and ClearLight
are retained at 1024 × 1024. Default, Dark and Mono also have native 32 × 32
exports for small-size review. The installed renderer maps Mono to the same
pixels as ClearLight. Default and Dark use distinct verified background colors.
The continuous frame remains white in Mono while the three inner planes use
distinct gray tones. The flat silhouette and separated plane edges remain
recognizable in the native 32-pixel exports.

Default and Mono were visually checked at 1024 and 32 pixels, and Dark at 1024.
Native export passed without renderer diagnostics. GUI editing was not verified:
the Mac was locked when UI access was attempted. The project was created from a
verified native document structure and validated by the actual renderer.

To regenerate an individual preview from this directory:

```sh
tool='/Applications/Xcode.app/Contents/Applications/Icon Composer.app/Contents/Executables/ictool'
"$tool" GlifiStore.icon --export-image --output-file previews/default.png \
  --platform macOS --rendition Default --width 1024 --height 1024 --scale 1 \
  --design-generation 27
```

`verification.json` records tool and output checks. `SHA256SUMS` covers the final
project, editable artwork, previews and this guide. The ZIP contains those same
final outputs and no downloaded sample artwork or temporary files.

## Design and format sources

The composition follows Apple's [app-icon guidance](https://developer.apple.com/design/human-interface-guidelines/app-icons)
and [Icon Composer workflow](https://developer.apple.com/documentation/xcode/creating-your-app-icon-using-icon-composer):
separate SVG artwork layers, native canvas/background and materials, appearance
variants, and no baked platform mask or lighting effects.

The empty document uses the installed Xcode macOS Icon Composer template.
Layer/group and specialization fields were checked against the actual native
icon document in Apple's [Landmarks sample](https://developer.apple.com/documentation/swiftui/landmarks-building-an-app-with-liquid-glass).
Only the document structure informed this project; all retained artwork is the
GlifiStore artwork and no Apple sample graphics are included.
