# Cabinet font specimen

The standalone HTML file displays the English and Russian table messages. It includes a text editor, search by wording or resource number, selectable mission and rank names, and editable numeric examples. The game exports the coordinates of the lit diodes and the SDR image of one lens. The browser places that same lens at each lit position.

To regenerate it, run the following in PowerShell from the source root. Point `$game` to a built executable next to its `Data` and `HD` directories. The verification profile is isolated from player settings.

```powershell
$game = (Resolve-Path .\bin\Release\SpaceCadetHD.exe).Path
$proof = New-Item -ItemType Directory -Force .\build\font-proof
$env:SPACECADET_VERIFY_DIR = $proof.FullName
$env:SPACECADET_EXPORT_MATRIX = '1'
$env:SDL_AUDIODRIVER = 'dummy'
$env:SDL_VIDEODRIVER = 'dummy'
try {
    $job = Start-Process -FilePath $game -ArgumentList '-sw','-verify','-reset' -WindowStyle Hidden -Wait -PassThru
    if ($job.ExitCode) { throw "Font export failed. See $proof\report.txt" }
    python tools/matrix-catalog/build.py $proof.FullName build/cabinet-messages.html
} finally {
    Remove-Item Env:SPACECADET_VERIFY_DIR,Env:SPACECADET_EXPORT_MATRIX,Env:SDL_AUDIODRIVER,Env:SDL_VIDEODRIVER
}
```

Open `build/cabinet-messages.html` in a browser. All rendering data and messages are embedded in that file. The inspector shows successive pages of a message together at the native panel width.

## Reviewing the face at cabinet size

Start with “Победа в финальной битве!” to compare the bowl of lowercase б with о and в. “Пауза” and the title after game over put Latin strokes, numerals and Cyrillic on the same display. The Windows score counters keep their original artwork. Both message panels draw the same round lens at each lit site. Set `SPACECADET_TYPE_PROOFS=1` during the verification export to capture these messages at window widths of 600 and 1200 pixels.

References for the letterforms included the manufacturer's [МЭЛТ character-generator chart, table 5](https://www.melt.com.ru/docs/MT-16S2H.pdf#page=8) and the [KeyRus 8×14 bitmap](https://github.com/rusq/fontpic/blob/master/fnt/08X14.FNT). The cabinet's glyphs are drawn for its own grid.
