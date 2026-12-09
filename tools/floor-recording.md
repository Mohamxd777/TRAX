# Record fourth-floor references

## Drive and record from the laptop

On the same network as TRAX, open PowerShell in the repo and run:

```powershell
node gateway/gateway.mjs --training 10.222.170.206
```

If Windows routes through another adapter, add the laptop's Wi-Fi IPv4 address
after the robot IP. Run `ipconfig` to find the current address.

Open http://127.0.0.1:3081 and sign in with the password printed in the terminal.
Use this dashboard as the car controller. Stop and disarm from the mobile
controller before switching, then close its camera preview and quit any
standalone recorder so the training dashboard is the only camera client.

Select **Show camera**, open **Camera tools**, then select **Start recording**
at Room 405 beside the hydrant.
The dashboard saves the JPEGs it is already previewing. Change the label and
select **Apply label** when you reach another room, or label the intervening
hallway as travel. Select **Pause** for breaks.

When finished, stop and disarm the car, then select **Export recording** to
download a `.tar` containing the JPEGs and `frames.jsonl`. Keep that archive
for analysis. Frames are held in the tab until exported. At the 64 MiB
recording limit, export and reload before starting another recording.

## Training firmware

Keep the application binary from the firmware already on the car before
uploading a training build. To generate a training sketch from that version:

```powershell
node tools/make-training-sketch.mjs ../TRAX-ir-v90/outputs/TRAX_HTTP_Starter
```

Build the generated `work/training-sketch/TRAX_HTTP_Starter` sketch with the
original board and partition scheme. Check that the application binary fits
the 1,310,720-byte OTA slot before uploading. Open the car's own dashboard from
the phone on the hotspot to drive, label, and export. Keep the downloaded
archive before restoring the original application binary through OTA.

## Standalone recorder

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
