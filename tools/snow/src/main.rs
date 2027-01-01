// SPDX-License-Identifier: GPL-2.0-only
//! snowplus: Nugget Linux on Snow's Macintosh Plus, without Apple's ROM.
//!
//! Snow (https://snowemu.com, MIT) copies the Macintosh Plus's hardware cycle by
//! cycle, the screen's share of the memory too. Its "ROM" here is a few
//! instructions of our own, which turn the start-up memory map off and wait;
//! Nugget's kernel and root are then put in memory and started, as
//! tools/plus does and Nugget's own mame/boot-linux.lua.
//!
//!   snowplus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk]
//!
//! The same arguments and script as tools/plus (see plus.c), without the hard disk.
//! Frames a second, after "mark": the pictures shown that differ from the one before.

use std::collections::BTreeMap;
use std::io::Write;
use std::{env, fs};

use anyhow::{Context, Result, bail};
use snow_core::cpu_m68k::cpu::{Breakpoint, HistoryEntry};
use snow_core::devices::bus_id;
use snow_core::emulator::comm::{EmulatorCommand as Cmd, EmulatorEvent, EmulatorSpeed};
use snow_core::emulator::{Emulator, MachineConfig, MouseMode};
use snow_core::keymap::{KeyEvent, Keymap};
use snow_core::mac::MacModel;
use snow_core::tickable::Tickable;

const HZ: f64 = 7_833_600.0;
const FRAME: u64 = 130_240; // cycles: 370 lines of 352

/// Our start-up code: no part of it is Apple's
fn rom() -> Vec<u8> {
    let mut r = vec![0u8; 128 * 1024];
    let code: &[u16] = &[
        0x0040, 0x0000, // the stack
        0x0040, 0x0010, // start at 0x400010
        0x0075, 0, 0, 0, // the version word Nugget's kernel looks at
        0x13fc, 0x007f, 0x00ef, 0xe7fe, // move.b #$7f, VIA's direction register A
        0x13fc, 0x006f, 0x00ef, 0xfffe, // move.b #$6f, its port A: memory at 0, the main screen
        0x60fe, // and wait
    ];
    for (i, w) in code.iter().enumerate() {
        r[i * 2..i * 2 + 2].copy_from_slice(&w.to_be_bytes());
    }
    r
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
fn script(name: &str) -> Result<BTreeMap<(u64, usize), Do>> {
    let mut all = BTreeMap::new();
    let mut add = |at: f64, what: Do| {
        let n = all.len();
        all.insert(((at * HZ) as u64, n), what);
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
        bail!("snowplus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk]");
    }
    let image = fs::read(&args[1])?;
    let end = (args[2].parse::<f64>()? * HZ) as u64;
    let (mut todo, mut dir, mut every, mut from, mut disk) = (BTreeMap::new(), None, 60, 0.0, None);
    for pair in args[3..].chunks(2) {
        let [what, value] = pair else { bail!("{}: what?", pair[0]) };
        match what.as_str() {
            "-s" => todo = script(value)?,
            "-o" => dir = Some(value.clone()),
            "-e" => every = value.parse()?,
            "-f" => from = value.parse()?,
            "-d" => disk = Some(value.clone()),
            _ => bail!("{what}: unknown"),
        }
    }

    let rom = rom();
    let mut machine = MachineConfig::new(&rom, MacModel::Plus);
    machine.ram_size = Some(4 * 1024 * 1024);
    machine.mouse_mode = MouseMode::RelativeHw;
    let (mut mac, displays, _) = Emulator::new(&machine, vec![])?;
    let screen = displays.into_iter().next().context("no screen")?.receiver;
    let cmd = mac.create_cmd_sender();
    let events = mac.create_event_recv();
    cmd.send(Cmd::SetSpeed(EmulatorSpeed::Uncapped))?;
    if let Some(disk) = disk {
        let drive = MacModel::Plus
            .buses()
            .iter()
            .filter(|b| b.id == bus_id::SWIM)
            .flat_map(|b| b.slots.iter().map(|s| s.id.clone()))
            .next()
            .context("no drive")?;
        cmd.send(Cmd::LoadMedia(bus_id::SWIM.to_string(), drive, disk.into(), true))?;
    }
    cmd.send(Cmd::Run)?;
    while mac.get_cycles() < 10_000 {
        mac.tick(1, ())?;
    }
    let write = |addr: u32, data: &[u8]| cmd.send(Cmd::InspectWrite { addr, data: data.to_vec(), phys: true });
    write(0x1000, &image)?;
    write(0x108, &[0, 0x40, 0, 0])?; // MemTop: 4 MB
    cmd.send(Cmd::CpuSetPC(0x1000))?;
    // Stopped at every interrupt (the screen's is one), so that no picture is missed:
    // left to itself it runs on past a whole one now and then
    cmd.send(Cmd::ToggleBreakpoint(Breakpoint::InterruptLevel(1)))?;
    let start = mac.get_cycles();
    // PROF=FILE, from second PROFFROM: where the time goes, as tools/plus has it
    let prof = env::var("PROF").ok();
    let prof_from = env::var("PROFFROM").ok().and_then(|s| s.parse().ok()).unwrap_or(0.0) * HZ;
    let (mut profiling, mut where_to) = (false, BTreeMap::<(u32, u16), (u64, u64)>::new());

    let (mut blanks, mut shown, mut up, mut lasted) = (0u32, Vec::new(), 0usize, [0u32; 7]);
    let mut mark: Option<(String, u64)> = None;
    loop {
        mac.tick(1, ())?;
        cmd.send(Cmd::Run)?; // (before any key: stopped, it ignores them)
        let now = mac.get_cycles() - start;
        while let Some(due) = todo.first_entry().filter(|e| e.key().0 <= now) {
            match due.remove() {
                Do::Key(k, up) => {
                    if k & 0x40 != 0 {
                        cmd.send(Cmd::KeyEvent(KeyEvent::KeyDown(0x79, Keymap::AkM0110)))?;
                    }
                    let code = (k & 0x3f) << 1 | 1;
                    cmd.send(Cmd::KeyEvent(if up {
                        KeyEvent::KeyUp(code, Keymap::AkM0110)
                    } else {
                        KeyEvent::KeyDown(code, Keymap::AkM0110)
                    }))?;
                }
                // (the low memory Mac OS keeps it in, which Nugget's pointer follows too)
                Do::Move(x, y) => {
                    let (x, y) = (x.to_be_bytes(), y.to_be_bytes());
                    write(0x828, &[y[0], y[1], x[0], x[1]])?;
                    write(0x8ce, &[0xff])?;
                }
                Do::Button(down) => cmd.send(Cmd::MouseUpdateRelative { relx: 0, rely: 0, btn: Some(down) })?,
                Do::Mark(name) => {
                    if let Some((name, at)) = &mark {
                        tell(name, &lasted, (now - at) as f64 / HZ);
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
            blanks = ((now + FRAME / 2) / FRAME) as u32;
            if let Some(dir) = dir.as_ref().filter(|_| blanks / every > was / every && now as f64 >= from * HZ) {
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
        tell(name, &lasted, (mac.get_cycles() - start - at) as f64 / HZ);
    }
    if let Some(name) = prof {
        let mut f = fs::File::create(name)?;
        for ((pc, op), (n, cycles)) in &where_to {
            writeln!(f, "{pc:x} {op:04x} {n} {cycles}")?;
        }
    }
    eprintln!("{blanks} blanks in {:.1} s", (mac.get_cycles() - start) as f64 / HZ);
    Ok(())
}
