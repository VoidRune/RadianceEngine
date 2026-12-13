@echo off
setlocal
if not defined BLENDER set "BLENDER=F:\Program Files\Blender Foundation\Blender 4.5\blender.exe"
set "ASSETS=%~dp0..\..\assets\Original"
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0obsidian_cluster.py" -- --out "%ASSETS%\ObsidianCluster" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0fountain.py" -- --out "%ASSETS%\Fountain" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0ground_materials.py" -- --out "%ASSETS%\Materials" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0critters.py" -- --out "%ASSETS%\Critters" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0hubprops.py" -- --out "%ASSETS%\HubProps" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0stations.py" -- --out "%ASSETS%\Stations" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0arcana.py" -- --out "%ASSETS%\Arcana" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0nature.py" -- --out "%ASSETS%\Nature" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0emberhold.py" -- --out "%ASSETS%\Emberhold" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0market.py" -- --out "%ASSETS%\Market" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0chess.py" -- --out "%ASSETS%\Chess" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0hooded.py" -- --out "%ASSETS%\Hero" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0frostmage.py" -- --out "%ASSETS%\FrostMage" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0voidmage.py" -- --out "%ASSETS%\VoidMage" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0armory.py" -- --out "%ASSETS%\Armory" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0crown.py" -- --out "%ASSETS%\Crown" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0frostcrown.py" -- --out "%ASSETS%\FrostCrown" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0glacier.py" -- --out "%ASSETS%\Glacier" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0ruins.py" -- --out "%ASSETS%\Ruins" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0observatory_materials.py" -- --out "%ASSETS%\Materials" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0citadel.py" -- --out "%ASSETS%\Citadel" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0summit.py" -- --out "%ASSETS%\Summit" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0crawler.py" -- --out "%ASSETS%\Crawler" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0abyss.py" -- --out "%ASSETS%\Abyss" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0leviathan.py" -- --out "%ASSETS%\Leviathan" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0harbor.py" -- --out "%ASSETS%\Harbor" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0abyssal.py" -- --out "%ASSETS%\Abyssal" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0forge.py" -- --out "%ASSETS%\Forge" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0mainportal.py" -- --out "%ASSETS%\MainPortal" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0orangetree.py" -- --out "%ASSETS%\AutumnTree" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0emberisland.py" -- --out "%ASSETS%\EmberIsland" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0emberheart.py" -- --out "%ASSETS%\EmberHeart" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0hubcliffs.py" -- --out "%ASSETS%\HubCliffs" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0hubdecor.py" -- --out "%ASSETS%\HubDecor" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0earthspike.py" -- --out "%ASSETS%\EarthSpike" || exit /b 1
"%BLENDER%" --background --factory-startup --python-exit-code 1 --python "%~dp0shadowgate.py" -- --out "%ASSETS%\ShadowGate" || exit /b 1
