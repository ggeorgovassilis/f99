---
name: screenshots
description: Update reference screenshots for end-to-end tests
---
End-to-end tests fail because the rendering implementation has changed and the reference screenshots are out of date. Update the reference screenshots by running the end-to-end tests and recording new screenshots. Follow these steps in the stated order:

1. Run end-to-end tests by executing the vscode task "E2E tests"
2. Run the vscode "Update screenshots" task
