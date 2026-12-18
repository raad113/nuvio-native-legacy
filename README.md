# AI files for Nuvio Clean Legacy

Downloaded once by Nuvio Clean Legacy on Google TV when "Find scenes with AI on this TV" is turned
on. The app checks each file's exact size and SHA-256 before using it. No picture ever leaves the TV.

- `scene_encoder.onnx`: TinyCLIP ViT-40M/32 image encoder, int8 ONNX (MIT, see `TINYCLIP_LICENSE.txt`).
- `scene_head_4.json`: the scene head (version 4) that turns the encoder's output into kissing /
  nudity / sex scores.
- `nudenet_320n.onnx`: NudeNet 320n detector (AGPL-3.0, see `NUDENET_LICENSE.txt`).
