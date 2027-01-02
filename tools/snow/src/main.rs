// SPDX-License-Identifier: GPL-2.0-only
//! snowplus: Nugget Linux on Snow's Macintosh Plus, SE, Classic or Lisa 2/10, without Apple's ROM.
//!
//! Snow (https://snowemu.com, MIT) copies the Macintosh Plus's hardware cycle by
//! cycle, the screen's share of the memory too. Its "ROM" here is a few
//! instructions of our own, which turn the start-up memory map off and wait;
//! Nugget's kernel and root are then put in memory and started, as
//! tools/plus does and Nugget's own mame/boot-linux.lua.
//!
//!   snowplus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk | -w DISK.dsk] [-a SOUND.wav]
//!
//! The same arguments and script as tools/plus (see plus.c), without the hard disk.
//! -w: the floppy isn't locked, and what Nugget writes on it is kept in the file. -a: what the
//! Mac's speaker played.
//! MODEL=SE or MODEL=Classic in the environment: that Mac, and not a Plus.
//! MODEL=Lisa: a Lisa 2/10 with 2 MB. IMAGE is then Nugget's for its hard disk (nugget-lisa.image),
//! started from a copy, and there is no floppy: -w FILE.image is where the disk goes as it is at the end. Its mouse only says how far it went, so the first
//! "move" takes a second longer, by way of the corner.
//! Frames a second, after "mark": the pictures shown that differ from the one before.

use std::collections::BTreeMap;
use std::io::Write;
use std::sync::{Arc, Mutex};
use std::{env, fs};

use anyhow::{Context, Result, bail};
use snow_core::cpu_m68k::cpu::{Breakpoint, HistoryEntry};
use snow_core::devices::{DeviceConfig, DeviceModel, FunctionConfig, HardDiskConfig, bus_id};
use snow_core::devices::floppy_manager::FloppyAccessMode;
use snow_core::emulator::comm::{EmulatorCommand as Cmd, EmulatorEvent, EmulatorSpeed};
use snow_core::emulator::{Emulator, MachineConfig, MouseMode};
use snow_core::keymap::{KeyEvent, Keymap};
use snow_core::mac::MacModel;
use snow_core::renderer::{AudioBuffer, AudioProvider, AudioSink};
use snow_core::tickable::Tickable;

/// How fast a model goes: cycles a second, and cycles a picture
fn clock(model: MacModel) -> (f64, u64) {
    if model == MacModel::Lisa210 { (5_093_760.0, 84_480) } else { (7_833_600.0, 130_240) }
}

/// Our start-up code: no part of it is Apple's. It leaves the VIA as each Mac's own ROM
/// does, and waits. The SE and Classic turn the start-up memory map off by themselves, as
/// soon as the ROM is read in its usual place; the Plus by a bit of the VIA's.
fn rom(model: MacModel) -> Vec<u8> {
    // the version word, which Nugget's kernel tells them apart by, and how large the ROM is
    let (version, size) = match model {
        MacModel::Plus => (0x0075, 128 * 1024),
        MacModel::SE => (0x0276, 256 * 1024),
        _ => (0x0276, 512 * 1024),
    };
    // port A: the main screen and sound pages, and the built-in drive (that bit's the memory
    // map on a Plus, and the other way up on an SE)
    let port_a = if model == MacModel::SE { 0x007f } else { 0x006f };
    let mut code: Vec<u16> = vec![
        0x0040, 0x0000, // the stack
        0x0040, 0x0010, // start at 0x400010
        version, 0, 0, 0,
        0x13fc, 0x007f, 0x00ef, 0xe7fe, // move.b #$7f, the VIA's direction register A
        0x13fc, port_a, 0x00ef, 0xfffe, // move.b #port_a, its port A
    ];
    if model != MacModel::Plus {
        code.extend([
            0x13fc, 0x00b7, 0x00ef, 0xe1fe, // move.b #$b7, its port B: the keyboard's lines idle
            0x13fc, 0x00b7, 0x00ef, 0xe5fe, // move.b #$b7, direction register B
        ]);
    }
    code.push(0x60fe); // and wait
    let mut r = vec![0u8; size];
    for (i, w) in code.iter().enumerate() {
        r[i * 2..i * 2 + 2].copy_from_slice(&w.to_be_bytes());
    }
    r
}

/// A Lisa's start-up code, no part of it Apple's: the memory map that Nugget's loader expects
/// (2 MB of memory from 0, the I/O at $FC0000, the ROM at $FE0000, and nothing else), and wait.
fn lisa_rom() -> Vec<u8> {
    let code = [
        0x0000u16, 0x0480, // the stack
        0x00fe, 0x0010, // start at $FE0010
        0, 0, 0, 0,
        // for each of the 128 segments: its mode and length (+0), and where it starts (+8)
        0x207c, 0x0000, 0x8000, //    movea.l #$8000,a0
        0x7000, 0x7200, //            moveq #0,d0; moveq #0,d1
        0x343c, 0x0700, //         1: move.w #$700,d2   memory, all 128 KB of it,
        0x0c40, 0x0010, 0x651a, //    cmpi.w #16,d0; bcs.s 4f
        0x343c, 0x0900, //            move.w #$900,d2   the I/O,
        0x0c40, 0x007e, 0x670e, //    cmpi.w #126,d0; beq.s 3f
        0x343c, 0x0f00, //            move.w #$f00,d2   the ROM,
        0x0c40, 0x007e, 0x6204, //    cmpi.w #126,d0; bhi.s 3f
        0x343c, 0x0c00, //            move.w #$c00,d2   or nothing
        0x7200, //                 3: moveq #0,d1
        0x3141, 0x0008, 0x3082, // 4: move.w d1,8(a0); move.w d2,(a0)
        0x0641, 0x0100, //            addi.w #256,d1    (in pages of 512 bytes)
        0xd1fc, 0x0002, 0x0000, //    adda.l #$20000,a0
        0x5240, //                    addq.w #1,d0
        0x0c40, 0x0080, 0x66c4, //    cmpi.w #128,d0; bne.s 1b
        0x4a39, 0x00fc, 0xe012, //    tst.b $FCE012     the map is on from here
        0x707c, 0x6148, //            moveq #$7c,d0; bsr.s cops: the mouse on
        0x60fe, //                    and wait
    ];
    // Nugget's kernel asks the ROM, at $FE00A8, to hand the keyboard's processor (the COPS) a
    // command, in d0: for the clock, and to switch off. The carry says if it failed
    let cops = [
        0x41f9u16, 0x00fc, 0xdd81, //     lea $FCDD81,a0    the keyboard's VIA
        0x1140, 0x001e, //                move.b d0,30(a0)  the command, ready on port A
        0x40e7, 0x007c, 0x0700, //        move.w sr,-(sp); ori.w #$700,sr
        0x0810, 0x0006, 0x67fa, //     1: btst #6,(a0); beq.s 1b
        0x0810, 0x0006, 0x66fa, //     2: btst #6,(a0); bne.s 2b    it's about to look
        0x117c, 0x00ff, 0x0006, //        move.b #-1,6(a0)  there it is
        0x720f, 0x51c9, 0xfffe, //        moveq #15,d1; 3: dbra d1,3b
        0x117c, 0x0000, 0x0006, //        move.b #0,6(a0)   and gone again
        0x46df, 0x023c, 0x00fe, 0x4e75, // move.w (sp)+,sr; andi.b #$fe,ccr; rts
    ];
    let mut r = vec![0u8; 16 * 1024];
    for (at, code) in [(0, code.as_slice()), (0xa8, cops.as_slice())] {
        for (i, w) in code.iter().enumerate() {
            r[at + i * 2..at + i * 2 + 2].copy_from_slice(&w.to_be_bytes());
        }
    }
    r
}

/// A key goes down or up. The SE's and Classic's keyboards number the arrows otherwise,
/// and send no byte before them.
fn key_events(model: MacModel, k: u8, up: bool) -> Vec<KeyEvent> {
    let event = |code, map| if up { KeyEvent::KeyUp(code, map) } else { KeyEvent::KeyDown(code, map) };
    if model != MacModel::Plus {
        let code = match k {
            0x4d => 0x3e,
            0x48 => 0x3d,
            0x46 => 0x3b,
            0x42 => 0x3c,
            _ => k,
        };
        return vec![event(code, Keymap::AekM0115)];
    }
    let mut all = Vec::new();
    if k & 0x40 != 0 {
        all.push(KeyEvent::KeyDown(0x79, Keymap::AkM0110));
    }
    all.push(event((k & 0x3f) << 1 | 1, Keymap::AkM0110));
    all
}

/// A key's number on a Mac, by the name or letter the script has
fn key_code(name: &str) -> Option<u8> {
    const LETTERS: &[u8] = b"asdfhgzxcv\x01bqweryt123465=97-80]ou[ip\nlj'k;\\,/nm.\t `";
    Some(match name {
        "UP" => 0x4d,
        "DOWN" => 0x48,
        "LEFT" => 0x46,
        "RIGHT" => 0x42,
        "SPACE" => 0x31,
        "RETURN" => 0x24,
        "COMMAND" => 0x37,
        "OPTION" => 0x3a,
        "SHIFT" => 0x38,
        "TAB" => 0x30,
        _ => {
            let c = name.bytes().next()?.to_ascii_lowercase();
            LETTERS.iter().position(|&l| l == c)? as u8
        }
    })
}

/// One thing to do. Key: its number, and whether it goes up
enum Do {
    Key(u8, bool),
    Move(u16, u16),
    Button(bool),
    Mark(String),
}

/// The script's lines, by the cycle each is due
fn script(name: &str, hz: f64) -> Result<BTreeMap<(u64, usize), Do>> {
    let mut all = BTreeMap::new();
    let mut add = |at: f64, what: Do| {
        let n = all.len();
        all.insert(((at * hz) as u64, n), what);
    };
    for line in fs::read_to_string(name)?.lines() {
        let w: Vec<&str> = line.split_whitespace().collect();
        let [at, what, rest @ ..] = w.as_slice() else { continue };
        let at: f64 = at.parse()?;
        let number = |i: usize| rest.get(i).and_then(|s| s.parse::<f64>().ok());
        match *what {
            "key" => {
                let k = key_code(rest.first().context("key: which")?).context("key: unknown")?;
                add(at, Do::Key(k, false));
                add(at + number(1).unwrap_or(0.1), Do::Key(k, true));
            }
            "move" => add(at, Do::Move(number(0).unwrap_or(0.0) as u16, number(1).unwrap_or(0.0) as u16)),
            "click" | "dbl" => {
                for i in 0..if *what == "dbl" { 2 } else { 1 } {
                    add(at + 0.25 * f64::from(i), Do::Button(true));
                    add(at + 0.25 * f64::from(i) + 0.1, Do::Button(false));
                }
            }
            "down" => add(at, Do::Button(true)),
            "up" => add(at, Do::Button(false)),
            "mark" => add(at, Do::Mark(rest.join(" "))),
            _ => bail!("the script: {line}"),
        }
    }
    Ok(all)
}

/// Takes the Mac's sound and keeps all of it: two channels, each from -1 to 1
#[derive(Clone, Default)]
struct Sound(Arc<Mutex<Vec<f32>>>);

/// Samples a second that Snow sends (core/src/mac/compact/bus.rs)
const SOUND_HZ: u32 = 22050;

impl AudioProvider for Sound {
    fn create_stream(&mut self, _: i32, _: u8, _: u16) -> Result<Box<dyn AudioSink>> {
        Ok(Box::new(self.clone()))
    }
}

impl AudioSink for Sound {
    fn send(&self, buffer: AudioBuffer) -> Result<()> {
        self.0.lock().unwrap().extend_from_slice(&buffer);
        Ok(())
    }
    fn is_full(&self) -> bool {
        false
    }
    fn is_empty(&self) -> bool {
        true
    }
}

impl Sound {
    /// As a WAV file, in 16 bits
    fn save(&self, name: &str) -> Result<()> {
        let all = self.0.lock().unwrap();
        let data: Vec<u8> = all.iter().flat_map(|v| ((v.clamp(-1.0, 1.0) * 32767.0) as i16).to_le_bytes()).collect();
        let n = data.len() as u32;
        let mut f = fs::File::create(name)?;
        f.write_all(b"RIFF")?;
        f.write_all(&(36 + n).to_le_bytes())?;
        f.write_all(b"WAVEfmt \x10\0\0\0\x01\0\x02\0")?;
        f.write_all(&SOUND_HZ.to_le_bytes())?;
        f.write_all(&(SOUND_HZ * 4).to_le_bytes())?;
        f.write_all(b"\x04\0\x10\0data")?;
        f.write_all(&n.to_le_bytes())?;
        f.write_all(&data)?;
        Ok(())
    }
}

/// The frame rate since a mark, as tools/plus prints it
fn tell(name: &str, lasted: &[u32; 7], secs: f64) {
    let n: u32 = lasted.iter().sum();
    eprint!("{name}: {:.1} frames a second; up for 1, 2, 3, 4, 5 and more blanks:", f64::from(n) / secs);
    lasted[1..].iter().for_each(|n| eprint!(" {n}"));
    eprintln!();
}

/// Sets the Mac up, starts Nugget in it, and then goes from one interrupt to the next: keys and the
/// mouse as the script says, and each picture looked at as it's shown
fn main() -> Result<()> {
    let args: Vec<String> = env::args().collect();
    if args.len() < 3 {
        bail!("snowplus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk | -w DISK.dsk] [-a SOUND.wav]");
    }
    let image = fs::read(&args[1])?;
    let model = match env::var("MODEL").as_deref() {
        Err(_) | Ok("Plus") => MacModel::Plus,
        Ok("SE") => MacModel::SE,
        Ok("Classic") => MacModel::Classic,
        Ok("Lisa") => MacModel::Lisa210,
        Ok(other) => bail!("MODEL={other}: Plus, SE, Classic or Lisa"),
    };
    let lisa = model == MacModel::Lisa210;
    let (hz, frame_time) = clock(model);
    let end = (args[2].parse::<f64>()? * hz) as u64;
    let (mut todo, mut dir, mut every, mut from, mut disk) = (BTreeMap::new(), None, 60, 0.0, None);
    let (mut unlocked, mut sound) = (false, None);
    for pair in args[3..].chunks(2) {
        let [what, value] = pair else { bail!("{}: what?", pair[0]) };
        match what.as_str() {
            "-s" => todo = script(value, hz)?,
            "-o" => dir = Some(value.clone()),
            "-e" => every = value.parse()?,
            "-f" => from = value.parse()?,
            "-d" | "-w" => (disk, unlocked) = (Some(value.clone()), what == "-w"),
            "-a" => sound = Some((Sound::default(), value.clone())),
            _ => bail!("{what}: unknown"),
        }
    }

    let rom = if lisa { lisa_rom() } else { rom(model) };
    // the Lisa's hard disk: a copy of the image, so that it's the same the next time
    let mut drives = vec![];
    let hard_disk = env::temp_dir().join(format!("snowplus-{}.image", std::process::id()));
    if lisa {
        fs::write(&hard_disk, &image)?;
        drives.push(DeviceConfig {
            bus: bus_id::LISA_PARALLEL.into(),
            slot: "0".into(),
            model: Some(DeviceModel::ProFile),
            rom: None,
            function: FunctionConfig::HardDisk(HardDiskConfig { media: Some(hard_disk.clone()), ..Default::default() }),
        });
    }
    let kept = disk.take_if(|_| lisa);
    let mut machine = MachineConfig::new(&rom, model);
    machine.ram_size = Some(if lisa { 2 } else { 4 } * 1024 * 1024);
    machine.mouse_mode = MouseMode::RelativeHw;
    let (mut mac, displays, refused) = Emulator::new(&machine, drives)?;
    if let Some(r) = refused.first() {
        bail!("{}", r.reason);
    }
    let screen = displays.into_iter().next().context("no screen")?.receiver;
    let cmd = mac.create_cmd_sender();
    let events = mac.create_event_recv();
    // (Snow only makes the sound at its own pace; Sound takes it at once, so that isn't slower)
    let speed = if sound.is_some() { EmulatorSpeed::Accurate } else { EmulatorSpeed::Uncapped };
    cmd.send(Cmd::SetSpeed(speed))?;
    if let Some((sound, _)) = &sound {
        mac.set_audio_provider(Arc::new(Mutex::new(sound.clone())))?;
    }
    let drive = model
        .buses()
        .iter()
        .filter(|b| b.id == bus_id::SWIM)
        .flat_map(|b| b.slots.iter().map(|s| s.id.clone()))
        .next();
    if let Some(disk) = disk {
        let drive = drive.clone().context("no drive for a floppy")?;
        let mode = if unlocked { FloppyAccessMode::Writeback } else { FloppyAccessMode::WriteProtected };
        cmd.send(Cmd::LoadFloppy(bus_id::SWIM.to_string(), drive, disk.into(), mode))?;
    }
    cmd.send(Cmd::Run)?;
    while mac.get_cycles() < 30_000 {
        mac.tick(1, ())?;
    }
    let write = |addr: u32, data: &[u8]| cmd.send(Cmd::InspectWrite { addr, data: data.to_vec(), phys: true });
    if lisa {
        // what the boot ROM would do: the disk's first block, after its 20 bytes of tags
        write(0x20000, image.get(20..532).context("not a ProFile's image")?)?;
        cmd.send(Cmd::CpuSetPC(0x20000))?;
    } else {
        write(0x1000, &image)?;
        write(0x108, &[0, 0x40, 0, 0])?; // MemTop: 4 MB
        cmd.send(Cmd::CpuSetPC(0x1000))?;
    }
    // Stopped at every interrupt (the screen's is one), so that no picture is missed:
    // left to itself it runs on past a whole one now and then
    cmd.send(Cmd::ToggleBreakpoint(Breakpoint::InterruptLevel(1)))?;
    let start = mac.get_cycles();
    // PROF=FILE, from second PROFFROM: where the time goes, as tools/plus has it
    let prof = env::var("PROF").ok();
    let prof_from = env::var("PROFFROM").ok().and_then(|s| s.parse().ok()).unwrap_or(0.0) * hz;
    let (mut profiling, mut where_to) = (false, BTreeMap::<(u32, u16), (u64, u64)>::new());

    let (mut blanks, mut shown, mut up, mut lasted) = (0u32, Vec::new(), 0usize, [0u32; 7]);
    let mut mark: Option<(String, u64)> = None;
    let mut at: Option<(i16, i16)> = None; // a Lisa's pointer
    loop {
        mac.tick(1, ())?;
        cmd.send(Cmd::Run)?; // (before any key: stopped, it ignores them)
        let now = mac.get_cycles() - start;
        while let Some(due) = todo.first_entry().filter(|e| e.key().0 <= now) {
            match due.remove() {
                Do::Key(k, up) => {
                    for e in key_events(model, k, up) {
                        cmd.send(Cmd::KeyEvent(e))?;
                    }
                }
                // (the low memory Mac OS keeps it in, which Nugget's pointer follows too)
                // (a Lisa's mouse only says how far it went: first to the corner, and from there)
                Do::Move(x, y) if lisa => {
                    let (x, y) = (i16::try_from(x)?, i16::try_from(y)?);
                    let (relx, rely) = match at {
                        Some((ax, ay)) => (x - ax, y - ay),
                        None => {
                            todo.insert((now + hz as u64, 0), Do::Move(x as u16, y as u16));
                            (-900, -500)
                        }
                    };
                    at = Some(if at.is_some() { (x, y) } else { (0, 0) });
                    cmd.send(Cmd::MouseUpdateRelative { relx, rely, btn: None })?;
                }
                Do::Move(x, y) => {
                    let (x, y) = (x.to_be_bytes(), y.to_be_bytes());
                    write(0x828, &[y[0], y[1], x[0], x[1]])?;
                    write(0x8ce, &[0xff])?;
                }
                Do::Button(down) => cmd.send(Cmd::MouseUpdateRelative { relx: 0, rely: 0, btn: Some(down) })?,
                Do::Mark(name) => {
                    if let Some((name, at)) = &mark {
                        tell(name, &lasted, (now - at) as f64 / hz);
                    }
                    lasted = [0; 7];
                    mark = Some((name, now));
                }
            }
        }
        if prof.is_some() && !profiling && now as f64 >= prof_from {
            profiling = true;
            cmd.send(Cmd::SetInstructionHistory(true))?;
        }
        while let Ok(e) = events.try_recv() {
            if let EmulatorEvent::InstructionHistory(all) = &e {
                for h in all {
                    if let HistoryEntry::Instruction(i) = h {
                        let op = i.raw.get(..2).map_or(0, |b| u16::from_be_bytes([b[0], b[1]]));
                        let w = where_to.entry((i.pc, op)).or_default();
                        *w = (w.0 + 1, w.1 + i.cycles as u64);
                    }
                }
                // (emptied, so that none is counted twice)
                cmd.send(Cmd::SetInstructionHistory(false))?;
                cmd.send(Cmd::SetInstructionHistory(true))?;
            }
            if let EmulatorEvent::UserMessage(_, text) = e {
                eprintln!("snow: {text}");
            }
        }
        let frame = screen.lock().unwrap().take();
        if let Some(frame) = frame {
            let (w, h) = (usize::from(frame.width()), usize::from(frame.height()));
            let rgba = frame.into_inner();
            let bits: Vec<u8> = rgba
                .chunks(32)
                .map(|px| (0..8).fold(0, |b, i| b << 1 | u8::from(px[i * 4] < 128)))
                .collect();
            // (by the clock, should one ever be missed)
            let was = blanks;
            blanks = ((now + frame_time / 2) / frame_time) as u32;
            if let Some(dir) = dir.as_ref().filter(|_| blanks / every > was / every && now as f64 >= from * hz) {
                let mut f = fs::File::create(format!("{dir}/f{:06}.pbm", blanks / every * every))?;
                write!(f, "P4\n{w} {h}\n")?;
                f.write_all(&bits)?;
            }
            up += (blanks - was) as usize;
            if bits != shown {
                lasted[up.min(6)] += 1;
                up = 0;
                shown = bits;
            }
        }
        if now >= end {
            break;
        }
    }
    if let Some((name, at)) = &mark {
        tell(name, &lasted, (mac.get_cycles() - start - at) as f64 / hz);
    }
    if let Some(name) = prof {
        let mut f = fs::File::create(name)?;
        for ((pc, op), (n, cycles)) in &where_to {
            writeln!(f, "{pc:x} {op:04x} {n} {cycles}")?;
        }
    }
    if lisa {
        // (with what Nugget wrote on it)
        if let Some(to) = kept {
            fs::copy(&hard_disk, to)?;
        }
        fs::remove_file(&hard_disk)?;
    }
    if let Some(drive) = drive.filter(|_| unlocked) {
        cmd.send(Cmd::WriteFloppy(bus_id::SWIM.to_string(), drive))?;
        mac.tick(1, ())?;
        while let Ok(e) = events.try_recv() {
            if let EmulatorEvent::UserMessage(_, text) = e {
                eprintln!("snow: {text}");
            }
        }
    }
    if let Some((sound, name)) = sound {
        sound.save(&name)?;
    }
    eprintln!("{blanks} blanks in {:.1} s", (mac.get_cycles() - start) as f64 / hz);
    Ok(())
}
