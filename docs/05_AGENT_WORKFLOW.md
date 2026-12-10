# 05 — Autonomous Build Loop & Self-Verification Protocol

## 1. Living State Tracker (`docs/PROGRESS.md`)
- You MUST maintain `docs/PROGRESS.md` as the single source of truth for build status.
- After completing any file creation, compile check, or Unreal MCP scene task, update `docs/PROGRESS.md` with:
  1. Completed files & Blueprints (`[x]`)
  2. Last verified macOS / Windows build status (`PASS` / `FAIL` + compiler output summary)
  3. Any architectural deviations or newly exposed `UPROPERTY` hooks
  4. The exact next task from `docs/04_VERTICAL_SLICE_BUILD_PLAN.md`

## 2. Mandatory Compile-Before-Advance Rule
- Never advance from Milestone N to Milestone N+1 until C++ compiles cleanly on macOS via UnrealBuildTool (`Mac Development Editor`):
  - Run build command via terminal:
    `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" Frontier1755Editor Mac Development -Project="$(pwd)/Frontier1755.uproject" -WaitMutex`
    *(Adjust UE path if installed in a custom directory).*
  - If compiler errors occur, read the exact error lines, fix the C++ headers/sources, and re-run the build until `0 errors` is confirmed.

## 3. End-of-Turn Self-Prompt Protocol
At the end of EVERY response, you MUST conclude with:
1. **Verification Status:** Confirm whether the build compiled and which Milestone checks passed.
2. **Git Checkpoint Command:** Provide the exact `git add` & `git commit` command for the completed sub-step.
3. **Next Action (Ready to Execute):** State the exact next sub-step from `docs/04_VERTICAL_SLICE_BUILD_PLAN.md` and ask: *"Reply `continue` to execute this step, or specify adjustments."*