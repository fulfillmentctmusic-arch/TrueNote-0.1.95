# TrueNote 2.2

## มีอะไรใหม่
- **Auto Key**: ตรวจจับ Major / Natural Minor / Chromatic และตรวจจับใหม่เมื่อเปลี่ยนคีย์
- **Listen**: กดแล้วร้องหรือเล่นเมโลดี้ทีละโน้ต ระบบจะตั้ง Key/Scale ให้และปิด Auto Key (กดซ้ำเพื่อหยุดก่อนครบ)
- **Key/Scale ชุดเดียว** ใช้ทั้ง Auto-Tune และ Harmony
- **Harmony 1-3**: Volume, Gain (-24 ถึง +12 dB), Pre Delay (0-100 ms), Pan
- **Auto Gain**: ลดเฉพาะ Harmony รวมให้เบากว่าเสียงร้องหลักอย่างน้อยประมาณ 3 dB (ไม่เร่งเสียงขึ้น)
- **Robot**: แก้เสียงกระตุก

## Build
ต้องมี CMake 3.22+ และ Visual Studio 2022 (Windows) หรือ Xcode (macOS)

    cmake -B build
    cmake --build build --config Release

ผลลัพธ์อยู่ที่ `build/TrueNote_artefacts/Release/` (โฟลเดอร์ `VST3` และ `AAX`)
หรือ push ขึ้น GitHub แล้วดาวน์โหลดจากแท็บ Actions

## AAX และ Pro Tools
- ไฟล์ AAX ที่ build ได้ยัง **ไม่ได้เซ็น** ใช้ได้กับ Pro Tools Developer เท่านั้น
- Pro Tools รุ่นปกติต้องเซ็นด้วยเครื่องมือของ PACE ซึ่งต้องสมัคร Avid Developer ก่อน
- ที่ติดตั้ง: Windows `C:\\Program Files\\Common Files\\Avid\\Audio\\Plug-Ins`,
  macOS `/Library/Application Support/Avid/Audio/Plug-Ins`
