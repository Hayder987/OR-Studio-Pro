import QtQuick

// Crisp vector icons rendered via Canvas so zero emoji/font-glyph issues occur on any Windows PC.
Canvas {
    id: icon
    property string name: "plus"
    property color color: "#CBD5E1"
    property real strokeWidth: 1.6
    implicitWidth: 16
    implicitHeight: 16

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onVisibleChanged: if (visible) requestPaint()

    onPaint: {
        var ctx = getContext("2d");
        ctx.reset();
        var w = width, h = height;
        var s = Math.min(w, h) / 16.0;
        ctx.save();
        ctx.translate((w - 16 * s) / 2, (h - 16 * s) / 2);
        ctx.scale(s, s);
        ctx.strokeStyle = icon.color;
        ctx.fillStyle = icon.color;
        ctx.lineWidth = icon.strokeWidth;
        ctx.lineCap = "round";
        ctx.lineJoin = "round";

        var roundRect = function(x, y, rw, rh, r) {
            ctx.moveTo(x + r, y);
            ctx.lineTo(x + rw - r, y);
            ctx.quadraticCurveTo(x + rw, y, x + rw, y + r);
            ctx.lineTo(x + rw, y + rh - r);
            ctx.quadraticCurveTo(x + rw, y + rh, x + rw - r, y + rh);
            ctx.lineTo(x + r, y + rh);
            ctx.quadraticCurveTo(x, y + rh, x, y + rh - r);
            ctx.lineTo(x, y + r);
            ctx.quadraticCurveTo(x, y, x + r, y);
        };
        var n = icon.name;
        if (n === "plus") {
            ctx.beginPath(); ctx.moveTo(8, 3); ctx.lineTo(8, 13); ctx.moveTo(3, 8); ctx.lineTo(13, 8); ctx.stroke();
        } else if (n === "minus") {
            ctx.beginPath(); ctx.moveTo(3, 8); ctx.lineTo(13, 8); ctx.stroke();
        } else if (n === "close") {
            ctx.beginPath(); ctx.moveTo(4, 4); ctx.lineTo(12, 12); ctx.moveTo(12, 4); ctx.lineTo(4, 12); ctx.stroke();
        } else if (n === "search") {
            ctx.beginPath(); ctx.arc(7, 7, 4.2, 0, Math.PI * 2); ctx.moveTo(10.2, 10.2); ctx.lineTo(13.5, 13.5); ctx.stroke();
        } else if (n === "undo") {
            ctx.beginPath(); ctx.moveTo(5.5, 4); ctx.lineTo(2.5, 7); ctx.lineTo(5.5, 10);
            ctx.moveTo(3, 7); ctx.lineTo(9.5, 7); ctx.arc(9.5, 10, 3, -Math.PI/2, Math.PI/2, false); ctx.stroke();
        } else if (n === "redo") {
            ctx.beginPath(); ctx.moveTo(10.5, 4); ctx.lineTo(13.5, 7); ctx.lineTo(10.5, 10);
            ctx.moveTo(13, 7); ctx.lineTo(6.5, 7); ctx.arc(6.5, 10, 3, -Math.PI/2, Math.PI/2, true); ctx.stroke();
        } else if (n === "save") {
            ctx.beginPath(); roundRect(2.5, 2.5, 11, 11, 1.5); ctx.stroke();
            ctx.strokeRect(5, 2.5, 6, 4); ctx.strokeRect(4.5, 9, 7, 4.5);
        } else if (n === "export") {
            ctx.beginPath(); ctx.moveTo(8, 10); ctx.lineTo(8, 2.5); ctx.moveTo(5, 5.5); ctx.lineTo(8, 2.5); ctx.lineTo(11, 5.5);
            ctx.moveTo(2.5, 10); ctx.lineTo(2.5, 13); ctx.lineTo(13.5, 13); ctx.lineTo(13.5, 10); ctx.stroke();
        } else if (n === "settings") {
            ctx.beginPath(); ctx.arc(8, 8, 2.6, 0, Math.PI * 2); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 8, 5.5, 0, Math.PI * 2); ctx.setLineDash([2.1, 2.2]); ctx.stroke(); ctx.setLineDash([]);
        } else if (n === "media" || n === "video") {
            ctx.beginPath(); roundRect(2, 3, 12, 10, 1.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(6.6, 5.8); ctx.lineTo(10.5, 8); ctx.lineTo(6.6, 10.2); ctx.closePath(); ctx.fill();
        } else if (n === "audio") {
            ctx.beginPath(); ctx.arc(5, 11.5, 2, 0, Math.PI * 2); ctx.stroke();
            ctx.beginPath(); ctx.arc(11.5, 10, 2, 0, Math.PI * 2); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(7, 11.5); ctx.lineTo(7, 4); ctx.lineTo(13.5, 2.8); ctx.lineTo(13.5, 10); ctx.stroke();
        } else if (n === "text") {
            ctx.beginPath(); ctx.moveTo(3.5, 3.5); ctx.lineTo(12.5, 3.5); ctx.moveTo(8, 3.5); ctx.lineTo(8, 13); ctx.moveTo(6, 13); ctx.lineTo(10, 13); ctx.stroke();
        } else if (n === "effects" || n === "wand") {
            ctx.beginPath(); ctx.moveTo(3, 13); ctx.lineTo(11, 5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(11, 2); ctx.lineTo(11, 4.5); ctx.moveTo(9.75, 3.25); ctx.lineTo(12.25, 3.25); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(13, 7); ctx.lineTo(13, 9); ctx.moveTo(12, 8); ctx.lineTo(14, 8); ctx.stroke();
        } else if (n === "transitions") {
            ctx.beginPath(); ctx.moveTo(2.5, 4); ctx.lineTo(8, 8); ctx.lineTo(2.5, 12); ctx.closePath(); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(13.5, 4); ctx.lineTo(8, 8); ctx.lineTo(13.5, 12); ctx.closePath(); ctx.stroke();
        } else if (n === "stickers") {
            ctx.beginPath(); ctx.arc(8, 8, 5.8, 0, Math.PI * 2); ctx.stroke();
            ctx.beginPath(); ctx.arc(6, 6.6, 0.8, 0, Math.PI * 2); ctx.fill();
            ctx.beginPath(); ctx.arc(10, 6.6, 0.8, 0, Math.PI * 2); ctx.fill();
            ctx.beginPath(); ctx.arc(8, 8.3, 3.0, 0.25, Math.PI - 0.25); ctx.stroke();
        } else if (n === "captions") {
            ctx.beginPath(); roundRect(2, 3.5, 12, 9, 1.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(4.5, 7); ctx.lineTo(11.5, 7); ctx.moveTo(4.5, 9.8); ctx.lineTo(9.5, 9.8); ctx.stroke();
        } else if (n === "folder") {
            ctx.beginPath(); ctx.moveTo(2, 4.5); ctx.lineTo(6.2, 4.5); ctx.lineTo(7.5, 6); ctx.lineTo(14, 6);
            ctx.lineTo(14, 12.5); ctx.lineTo(2, 12.5); ctx.closePath(); ctx.stroke();
        } else if (n === "import") {
            ctx.beginPath(); ctx.moveTo(8, 2.5); ctx.lineTo(8, 10); ctx.moveTo(5, 7); ctx.lineTo(8, 10); ctx.lineTo(11, 7);
            ctx.moveTo(2.5, 11); ctx.lineTo(2.5, 13.5); ctx.lineTo(13.5, 13.5); ctx.lineTo(13.5, 11); ctx.stroke();
        } else if (n === "grid") {
            ctx.strokeRect(2.5, 2.5, 4.5, 4.5); ctx.strokeRect(9, 2.5, 4.5, 4.5);
            ctx.strokeRect(2.5, 9, 4.5, 4.5); ctx.strokeRect(9, 9, 4.5, 4.5);
        } else if (n === "list") {
            ctx.beginPath(); ctx.moveTo(3, 4.5); ctx.lineTo(13, 4.5); ctx.moveTo(3, 8); ctx.lineTo(13, 8); ctx.moveTo(3, 11.5); ctx.lineTo(13, 11.5); ctx.stroke();
        } else if (n === "play") {
            ctx.beginPath(); ctx.moveTo(5, 3); ctx.lineTo(13, 8); ctx.lineTo(5, 13); ctx.closePath(); ctx.fill();
        } else if (n === "pause") {
            ctx.fillRect(4, 3, 3, 10); ctx.fillRect(9, 3, 3, 10);
        } else if (n === "skipStart") {
            ctx.beginPath(); ctx.moveTo(3.5, 3.5); ctx.lineTo(3.5, 12.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(12.5, 3.5); ctx.lineTo(5.5, 8); ctx.lineTo(12.5, 12.5); ctx.closePath(); ctx.fill();
        } else if (n === "skipEnd") {
            ctx.beginPath(); ctx.moveTo(12.5, 3.5); ctx.lineTo(12.5, 12.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(3.5, 3.5); ctx.lineTo(10.5, 8); ctx.lineTo(3.5, 12.5); ctx.closePath(); ctx.fill();
        } else if (n === "prevFrame") {
            ctx.beginPath(); ctx.moveTo(4.5, 4); ctx.lineTo(4.5, 12); ctx.moveTo(11, 4); ctx.lineTo(7, 8); ctx.lineTo(11, 12); ctx.stroke();
        } else if (n === "nextFrame") {
            ctx.beginPath(); ctx.moveTo(11.5, 4); ctx.lineTo(11.5, 12); ctx.moveTo(5, 4); ctx.lineTo(9, 8); ctx.lineTo(5, 12); ctx.stroke();
        } else if (n === "volume") {
            ctx.beginPath(); ctx.moveTo(2.5, 6); ctx.lineTo(5.5, 6); ctx.lineTo(9, 3.2); ctx.lineTo(9, 12.8); ctx.lineTo(5.5, 10); ctx.lineTo(2.5, 10); ctx.closePath(); ctx.stroke();
            ctx.beginPath(); ctx.arc(9.5, 8, 2.8, -0.8, 0.8); ctx.stroke();
        } else if (n === "mute") {
            ctx.beginPath(); ctx.moveTo(2.5, 6); ctx.lineTo(5.5, 6); ctx.lineTo(9, 3.2); ctx.lineTo(9, 12.8); ctx.lineTo(5.5, 10); ctx.lineTo(2.5, 10); ctx.closePath(); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(11, 6); ctx.lineTo(14, 10); ctx.moveTo(14, 6); ctx.lineTo(11, 10); ctx.stroke();
        } else if (n === "eye") {
            ctx.beginPath(); ctx.moveTo(1.8, 8); ctx.quadraticCurveTo(8, 2.5, 14.2, 8); ctx.quadraticCurveTo(8, 13.5, 1.8, 8); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 8, 2.0, 0, Math.PI * 2); ctx.fill();
        } else if (n === "eyeOff") {
            ctx.beginPath(); ctx.moveTo(2, 8); ctx.quadraticCurveTo(8, 3, 14, 8); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(3, 3); ctx.lineTo(13, 13); ctx.stroke();
        } else if (n === "lock") {
            ctx.beginPath(); roundRect(3.5, 7, 9, 6.5, 1.2); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 7, 2.6, Math.PI, 0); ctx.stroke();
        } else if (n === "unlock") {
            ctx.beginPath(); roundRect(3.5, 7, 9, 6.5, 1.2); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 6.5, 2.6, Math.PI, -0.3); ctx.stroke();
        } else if (n === "cursor") {
            ctx.beginPath(); ctx.moveTo(4, 2.5); ctx.lineTo(4, 13); ctx.lineTo(7, 10.2); ctx.lineTo(10, 13.5); ctx.lineTo(11.3, 12.6); ctx.lineTo(8.5, 9.5); ctx.lineTo(12.2, 9.2); ctx.closePath(); ctx.fill();
        } else if (n === "split") {
            ctx.beginPath(); ctx.moveTo(8, 2); ctx.lineTo(8, 14); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(3, 5); ctx.lineTo(5.8, 5); ctx.lineTo(5.8, 11); ctx.lineTo(3, 11); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(13, 5); ctx.lineTo(10.2, 5); ctx.lineTo(10.2, 11); ctx.lineTo(13, 11); ctx.stroke();
        } else if (n === "trimLeft") {
            ctx.beginPath(); ctx.moveTo(5, 3); ctx.lineTo(5, 13); ctx.moveTo(8, 5); ctx.lineTo(12, 5); ctx.lineTo(12, 11); ctx.lineTo(8, 11); ctx.stroke();
        } else if (n === "trimRight") {
            ctx.beginPath(); ctx.moveTo(11, 3); ctx.lineTo(11, 13); ctx.moveTo(8, 5); ctx.lineTo(4, 5); ctx.lineTo(4, 11); ctx.lineTo(8, 11); ctx.stroke();
        } else if (n === "trash") {
            ctx.beginPath(); ctx.moveTo(3, 4.5); ctx.lineTo(13, 4.5); ctx.moveTo(6, 4.5); ctx.lineTo(6, 2.8); ctx.lineTo(10, 2.8); ctx.lineTo(10, 4.5);
            ctx.moveTo(4.2, 4.5); ctx.lineTo(5, 13); ctx.lineTo(11, 13); ctx.lineTo(11.8, 4.5); ctx.stroke();
        } else if (n === "marker") {
            ctx.beginPath(); ctx.moveTo(4.5, 2.5); ctx.lineTo(11.5, 2.5); ctx.lineTo(11.5, 9); ctx.lineTo(8, 13); ctx.lineTo(4.5, 9); ctx.closePath(); ctx.stroke();
        } else if (n === "magnet") {
            ctx.beginPath(); ctx.moveTo(4, 3); ctx.lineTo(4, 8.5); ctx.arc(8, 8.5, 4, Math.PI, 0, true); ctx.lineTo(12, 3);
            ctx.moveTo(4, 5.5); ctx.lineTo(6.2, 5.5); ctx.moveTo(9.8, 5.5); ctx.lineTo(12, 5.5); ctx.stroke();
        } else if (n === "link") {
            ctx.beginPath(); roundRect(2, 5.5, 6.2, 5, 2.5); ctx.stroke();
            ctx.beginPath(); roundRect(7.8, 5.5, 6.2, 5, 2.5); ctx.stroke();
        } else if (n === "mic") {
            ctx.beginPath(); roundRect(5.8, 2.5, 4.4, 7.2, 2.2); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 7.5, 4, 0, Math.PI); ctx.moveTo(8, 11.5); ctx.lineTo(8, 13.8); ctx.stroke();
        } else if (n === "crop") {
            ctx.beginPath(); ctx.moveTo(5, 2); ctx.lineTo(5, 11); ctx.lineTo(14, 11);
            ctx.moveTo(2, 5); ctx.lineTo(11, 5); ctx.lineTo(11, 14); ctx.stroke();
        } else if (n === "fullscreen") {
            ctx.beginPath(); ctx.moveTo(2.5, 6); ctx.lineTo(2.5, 2.5); ctx.lineTo(6, 2.5);
            ctx.moveTo(10, 2.5); ctx.lineTo(13.5, 2.5); ctx.lineTo(13.5, 6);
            ctx.moveTo(13.5, 10); ctx.lineTo(13.5, 13.5); ctx.lineTo(10, 13.5);
            ctx.moveTo(6, 13.5); ctx.lineTo(2.5, 13.5); ctx.lineTo(2.5, 10); ctx.stroke();
        } else if (n === "dots") {
            ctx.beginPath(); ctx.arc(3.5, 8, 1.1, 0, Math.PI * 2); ctx.fill();
            ctx.beginPath(); ctx.arc(8, 8, 1.1, 0, Math.PI * 2); ctx.fill();
            ctx.beginPath(); ctx.arc(12.5, 8, 1.1, 0, Math.PI * 2); ctx.fill();
        } else if (n === "zoomOut") {
            ctx.beginPath(); ctx.arc(7, 7, 4.2, 0, Math.PI * 2); ctx.moveTo(5, 7); ctx.lineTo(9, 7); ctx.moveTo(10.2, 10.2); ctx.lineTo(13.5, 13.5); ctx.stroke();
        } else if (n === "zoomIn") {
            ctx.beginPath(); ctx.arc(7, 7, 4.2, 0, Math.PI * 2); ctx.moveTo(5, 7); ctx.lineTo(9, 7); ctx.moveTo(7, 5); ctx.lineTo(7, 9); ctx.moveTo(10.2, 10.2); ctx.lineTo(13.5, 13.5); ctx.stroke();
        } else if (n === "keyboard") {
            ctx.beginPath(); roundRect(1.8, 4, 12.4, 8, 1.4); ctx.stroke();
            ctx.fillRect(4, 6.2, 1.4, 1.2); ctx.fillRect(6.5, 6.2, 1.4, 1.2); ctx.fillRect(9, 6.2, 1.4, 1.2); ctx.fillRect(11.3, 6.2, 1.2, 1.2);
            ctx.fillRect(5, 9, 6, 1.2);
        } else if (n === "panelLeft") {
            ctx.beginPath(); roundRect(2, 3, 12, 10, 1.2); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(6, 3); ctx.lineTo(6, 13); ctx.stroke();
        } else if (n === "panelRight") {
            ctx.beginPath(); roundRect(2, 3, 12, 10, 1.2); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(10, 3); ctx.lineTo(10, 13); ctx.stroke();
        } else if (n === "panelBottom") {
            ctx.beginPath(); roundRect(2, 3, 12, 10, 1.2); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(2, 9.2); ctx.lineTo(14, 9.2); ctx.stroke();
        } else if (n === "ripple") {
            ctx.beginPath(); ctx.moveTo(2.5, 8); ctx.lineTo(13.5, 8); ctx.moveTo(5.5, 4); ctx.lineTo(5.5, 12); ctx.moveTo(10.5, 4); ctx.lineTo(10.5, 12); ctx.stroke();
        } else if (n === "cover") {
            ctx.beginPath(); roundRect(2.5, 2.5, 11, 11, 1.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(5.5, 9.5); ctx.lineTo(10.5, 4.5); ctx.stroke();
        } else if (n === "chevronDown") {
            ctx.beginPath(); ctx.moveTo(4.5, 6.5); ctx.lineTo(8, 10); ctx.lineTo(11.5, 6.5); ctx.stroke();
        } else if (n === "terminal") {
            ctx.beginPath(); roundRect(2, 3, 12, 10, 1.5); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(5, 6.5); ctx.lineTo(7.5, 8.2); ctx.lineTo(5, 10); ctx.moveTo(8.8, 10); ctx.lineTo(11.2, 10); ctx.stroke();
        } else if (n === "extractAudio") {
            ctx.beginPath(); ctx.moveTo(3, 5.5); ctx.lineTo(3, 10.5); ctx.moveTo(6, 3.5); ctx.lineTo(6, 12.5);
            ctx.moveTo(9, 6); ctx.lineTo(9, 10); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(12.2, 4); ctx.lineTo(12.2, 12); ctx.moveTo(10.2, 10); ctx.lineTo(12.2, 12); ctx.lineTo(14.2, 10); ctx.stroke();
        } else if (n === "star" || n === "starFilled") {
            ctx.beginPath();
            for (var si = 0; si < 5; ++si) {
                var a1 = -Math.PI / 2 + si * (2 * Math.PI / 5);
                var a2 = a1 + Math.PI / 5;
                var x1 = 8 + Math.cos(a1) * 5.6, y1 = 8.2 + Math.sin(a1) * 5.6;
                var x2 = 8 + Math.cos(a2) * 2.4, y2 = 8.2 + Math.sin(a2) * 2.4;
                if (si === 0) ctx.moveTo(x1, y1); else ctx.lineTo(x1, y1);
                ctx.lineTo(x2, y2);
            }
            ctx.closePath();
            if (n === "starFilled") ctx.fill(); else ctx.stroke();
        } else if (n === "warning") {
            ctx.beginPath(); ctx.moveTo(8, 2.5); ctx.lineTo(14, 13); ctx.lineTo(2, 13); ctx.closePath(); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(8, 6.2); ctx.lineTo(8, 9.6); ctx.stroke();
            ctx.beginPath(); ctx.arc(8, 11.4, 0.7, 0, Math.PI * 2); ctx.fill();
        }
        ctx.restore();
    }
}
