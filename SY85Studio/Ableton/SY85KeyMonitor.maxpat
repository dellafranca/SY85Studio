{
  "patcher": {
    "fileversion": 1,
    "appversion": {
      "major": 8,
      "minor": 6,
      "revision": 0,
      "architecture": "x64",
      "modernui": 1
    },
    "rect": [
      0,
      0,
      450,
      250
    ],
    "openinpresentation": 1,
    "boxes": [
      {
        "box": {
          "id": "in",
          "maxclass": "newobj",
          "patching_rect": [
            24,
            44,
            50,
            22
          ],
          "text": "midiin"
        }
      },
      {
        "box": {
          "id": "out",
          "maxclass": "newobj",
          "patching_rect": [
            24,
            183,
            57,
            22
          ],
          "text": "midiout"
        }
      },
      {
        "box": {
          "id": "tap",
          "maxclass": "newobj",
          "patching_rect": [
            140,
            103,
            153,
            22
          ],
          "text": "js SY85KeyMonitor.js"
        }
      },
      {
        "box": {
          "id": "send",
          "maxclass": "newobj",
          "patching_rect": [
            140,
            183,
            182,
            22
          ],
          "text": "udpsend 127.0.0.1 45887"
        }
      },
      {
        "box": {
          "id": "load",
          "maxclass": "newobj",
          "patching_rect": [
            338,
            44,
            58,
            22
          ],
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "one",
          "maxclass": "message",
          "patching_rect": [
            338,
            74,
            30,
            22
          ],
          "text": "1"
        }
      },
      {
        "box": {
          "id": "timer",
          "maxclass": "newobj",
          "patching_rect": [
            338,
            104,
            66,
            22
          ],
          "text": "qmetro 50"
        }
      },
      {
        "box": {
          "id": "clear",
          "maxclass": "message",
          "patching_rect": [
            338,
            144,
            47,
            22
          ],
          "text": "clear",
          "presentation": 1,
          "presentation_rect": [
            7,
            30,
            47,
            22
          ]
        }
      },
      {
        "box": {
          "id": "name",
          "maxclass": "comment",
          "patching_rect": [
            24,
            12,
            350,
            22
          ],
          "text": "SY85 Studio key monitor | transparent MIDI pass-through",
          "presentation": 1,
          "presentation_rect": [
            7,
            6,
            155,
            20
          ]
        }
      }
    ],
    "lines": [
      {
        "patchline": {
          "source": [
            "in",
            0
          ],
          "destination": [
            "out",
            0
          ],
          "order": 0
        }
      },
      {
        "patchline": {
          "source": [
            "in",
            0
          ],
          "destination": [
            "tap",
            0
          ],
          "order": 1
        }
      },
      {
        "patchline": {
          "source": [
            "tap",
            0
          ],
          "destination": [
            "send",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "load",
            0
          ],
          "destination": [
            "one",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "one",
            0
          ],
          "destination": [
            "timer",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "timer",
            0
          ],
          "destination": [
            "tap",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "clear",
            0
          ],
          "destination": [
            "tap",
            0
          ]
        }
      }
    ],
    "dependency_cache": [
      {
        "name": "SY85KeyMonitor.js",
        "type": "TEXT",
        "implicit": 1
      }
    ]
  }
}
