# SDRotator
Satellite Dish mount using ESP32-S3 Devboard

# Features
> [!WARNING]
> Since I don't have any motors and motor controllers at this point, well SDRotator doesn't have motor control and tracking (for now)

- Fetching Azimuth and Elevation of the satellite
- WiFi NTP syncing 
- CPU Overheat Protection
- Basic Command Line User Inteface
  
# ToDos
- [ ] Motor control
- [ ] Gpredict/SatDump compatibility
- [ ] Calibration
- [ ] Updating TLE data via WiFi
- [ ] Maybe some kind of webgui or sum?
- [ ] Add compatibility for small 128x64 oled screens
- [ ] Add switch if satellite is visible

# Mount contains hardware
- 2x Nema 17 rotors
- 2x DRV8825 StepStick
- 4x JST-PH 2,00mm 6pin
- SPF5189 0,6dB RF 0,1-4000MHz
- 2x 00uF / 35V 6x11mm LOW ESR Capacitor
- 2x Z-15GQ22-B NO+NC IP40

### Piece of shit code but quoting my friend "If it works it ain't shit"
