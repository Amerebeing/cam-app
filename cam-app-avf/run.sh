#!/bin/bash
# Run the AVFoundation camera app from the .app bundle.
# This ensures macOS camera permission dialogs work correctly.
DIR="$(cd "$(dirname "$0")" && pwd)"
open "$DIR/build/cam_app.app"
