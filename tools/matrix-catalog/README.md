# Cabinet font specimen

The standalone HTML file displays the English and Russian table messages. It includes a text editor, search by wording or resource number, selectable mission and rank names, and editable numeric examples. It uses the glyph positions and SDR lens samples exported by the Windows game with the HD assets installed.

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
