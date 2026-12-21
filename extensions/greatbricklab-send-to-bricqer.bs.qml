// Copyright (C) 2026 GreatBrickLab
// SPDX-License-Identifier: GPL-3.0-only

// Send to Bricqer: copies the full path of the current saved .bsx file to the
// clipboard and opens GBL's Bricqer batches page in the default browser.
// The sorter signs in to Bricqer as usual, opens or creates the batch, and
// uses View... > BrickStore to paste the path into the file picker (or drags
// the file in).
//
// No Bricqer credentials, no helper server and no Bricqer API calls.
// BrickStore extensions cannot save documents, so an untitled or modified
// document is refused with a reminder to save it first (Ctrl+S).

import BrickStore 1.0
import QtQuick 2.12

Script {
    name: "Send to Bricqer"
    author: "GreatBrickLab"
    version: "0.1"

    readonly property string batchesUrl: "https://greatbricklab.bricqer.com/inventory/"

    ExtensionScriptAction {
        text: qsTr("Send to Bricqer")
        actionFunction: sendToBricqer
    }

    function sendToBricqer()
    {
        let doc = BrickStore.activeDocument
        if (!doc)
            throw new Error(qsTr("No open document. Open and save a BrickStore (.bsx) file first, then click Send to Bricqer."))

        let path = doc.filePath
        if (!path.length || doc.modified)
            throw new Error(qsTr("Please save this file first (Ctrl+S), then click Send to Bricqer again."))

        Clipboard.setText(path)
        Qt.openUrlExternally(batchesUrl)
    }
}
