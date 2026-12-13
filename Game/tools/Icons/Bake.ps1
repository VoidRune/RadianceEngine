param([int]$Size = 192)
$root = Resolve-Path (Join-Path $PSScriptRoot "..\..\..")
Add-Type -Path (Join-Path $PSScriptRoot "Bake.cs") -ReferencedAssemblies System.Drawing
$baked = [IconBake]::Run((Join-Path $root "Game\assets\Icons\Picks"), (Join-Path $root "bin\windows-x86_64\Game\res\Textures\Icons"), $Size)
Write-Output "Baked $baked icon(s)"
