---
name: ue-verify
description: Use to verify a MechaSRPG change on Windows by building the editor, running the project automation suite, and exercising a named L_Test_ map in PIE.
---

# Verify MechaSRPG on Windows

Take the map name as input. Read README.md and the Windows editor verification section of AGENTS.md. Use the checkout under test for the project and the installed UE 5.8 directory for the engine.

1. Build MechaSRPGEditor in Development Editor / Win64. In PowerShell, set `$engine` to the engine installation root, `$project` to the absolute path of MechaSRPG.uproject, and `$log` to a unique absolute path under the workspace's Saved/Logs. Run:

   ```powershell
   & "$engine/Engine/Build/BatchFiles/Build.bat" MechaSRPGEditor Win64 Development "-Project=$project" -WaitMutex
   ```

2. Run the entire project automation suite. The MechaSRPG filter selects tests with the MechaSRPG. prefix. Check the process exit code and the full log for test results and queue completion.

   ```powershell
   & "$engine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -Unattended -NullRHI -NoSound -NoSplash '-ExecCmds=Automation RunTests MechaSRPG' '-TestExit=Automation Test Queue Empty' "-abslog=$log" -stdout
   ```

3. Open the same project in UnrealEditor.exe with a separate Saved/Logs file. Load the requested map in the Content Browser. Find the editor window with agent-desktop list-windows and inspect it with `snapshot --window-id <id> -i`. Follow AGENTS.md for installation checks and ref use. If Slate does not expose the Play control, use `--headed press alt+p --window-id <id>`. Capture the playing viewport with `screenshot --window-id <id> <path>`. End PIE with `--headed press escape --window-id <id>` and capture the returned editor viewport.
4. Match the viewport to the requested map. In the same editor log, check for a Bringing World entry and BeginTearingDown for that map's UEDPIE world.
5. Return a table with build, automation, PIE start, map display, and PIE exit. Give each a pass, fail, or unexecuted status and the corresponding log or screenshot. Include the actual desktop tool and automation test counts.
