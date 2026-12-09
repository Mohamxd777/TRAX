# Record fourth-floor references

On a laptop with Node.js 22 or later, join the robot's Wi-Fi network. From the
repository root, run the recorder with the robot's IP address:

```powershell
node tools/record-floor.mjs 192.168.1.123
```

The recorder starts paused. At the reference position beside the fire hydrant,
type `405 | tile 0 | fire hydrant | outbound` and press Enter. Hold still for a
few snapshots, then type `travel | outbound` and drive using the TRAX dashboard.
At each doorway, stop and type a label with the room, tile index, side, and
travel direction. Take views approaching and passing the doorway in both
directions, using separate labels as you change position. Use `/pause` to pause
and `/quit` to finish. The optional second command-line argument sets the delay
between captures in milliseconds, with a default of 750 ms.

Each session saves numbered JPEGs and a `frames.jsonl` index under
`work/floor-recordings/`. Each index row records the filename, frame number,
capture request timestamp, and the label you entered. Keep the whole session
folder together when copying it back for visual analysis. Git ignores it.

To move the recorder to a different laptop, copy `record-floor.mjs` and run it
with Node.js from the folder where you want the `work` directory, or check out
the branch on the laptop and use the command above. The recorder connects
directly to port 81 on TRAX.
