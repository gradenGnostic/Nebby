//! Stage-based estimates, not a claim that compiler work is evenly distributed.
use std::{io::{Read, Seek, SeekFrom}, path::Path, time::Instant};

pub struct BuildProgress {
    started: Instant,
    offset: u64,
    pending: String,
    stage: usize,
    fraction: f32,
    pub label: String,
}
impl BuildProgress {
    pub fn new(log: &Path) -> Self {
        Self { started: Instant::now(), offset: log.metadata().map_or(0, |m|m.len()),
            pending: String::new(), stage: 0, fraction: 0., label: "Starting build".into() }
    }
    pub fn update(&mut self, log: &Path) {
        let Ok(mut file)=std::fs::File::open(log) else{return;};
        if file.metadata().is_ok_and(|m|m.len()<self.offset) {self.offset=0;self.pending.clear();}
        if file.seek(SeekFrom::Start(self.offset)).is_err(){return;}
        let mut bytes=Vec::new();
        if file.take(65536).read_to_end(&mut bytes).is_err(){return;}
        self.offset+=bytes.len() as u64;
        self.pending.push_str(&String::from_utf8_lossy(&bytes));
        while let Some(end)=self.pending.find(['\n','\r']) {
            let line=self.pending[..end].to_owned();
            self.pending.drain(..=end);
            self.observe(&line);
        }
        // Bound malformed compiler output without newlines.
        if self.pending.len()>65536 {self.pending.clear();}
    }
    fn observe(&mut self, line: &str) {
        if let Some(label)=line.strip_prefix("STAGE ") {
            let stage=match label {
                "Preparing game"=>0,
                "Analyzing executable"|"Analysis cache current"=>1,
                "Generating recompilation"=>2,
                s if s.starts_with("Recomp cache current")=>2,
                "Building native CTR service SDK"=>3,
                "Building native filesystem SDK"=>4,
                "Building native renderer SDK"=>5,
                "Building native runtime"=>6,
                "Finalizing"=>7,
                "Ready"=>8,
                _=>return,
            };
            self.stage=stage;self.label=label.into();
            self.fraction=self.fraction.max(stage as f32/8.);
        } else if let Some((done,total))=compiler_units(line).filter(|_|self.stage<8) {
            self.fraction=self.fraction.max((self.stage as f32+done as f32/total as f32)/8.).min(0.99);
        }
    }
    pub fn fraction(&self)->f32{self.fraction}
    pub fn timing(&self)->String{
        let elapsed=self.started.elapsed().as_secs();
        if elapsed<5 || self.fraction<0.05 {
            format!("Elapsed {} · Estimating remaining time…",duration(elapsed))
        } else {
            let remaining=(elapsed as f64*(1.-self.fraction as f64)/self.fraction as f64).ceil()as u64;
            format!("Elapsed {} · About {} remaining (stage estimate)",duration(elapsed),duration(remaining.max(1)))
        }
    }
}
fn compiler_units(line:&str)->Option<(u64,u64)>{
    let bracket=line.strip_prefix('[')?.split_once(']')?.0;
    if let Some(percent)=bracket.trim().strip_suffix('%') {
        let done=percent.trim().parse::<u64>().ok()?;
        return (done<=100).then_some((done,100));
    }
    let (done,total)=bracket.split_once('/')?;
    let (done,total)=(done.trim().parse().ok()?,total.trim().parse().ok()?);
    (total>0&&done<=total).then_some((done,total))
}
fn duration(seconds:u64)->String{
    if seconds>=3600{format!("{}h {}m",seconds/3600,(seconds%3600)/60)}
    else if seconds>=60{format!("{}m {}s",seconds/60,seconds%60)}
    else{format!("{seconds}s")}
}
#[cfg(test)]
mod tests{
    use super::*;
    #[test]fn stages_and_compiler_progress(){
        let mut p=BuildProgress::new(Path::new("/nonexistent"));
        p.observe("STAGE Analysis cache current");assert_eq!(p.fraction(),0.125);
        p.observe("STAGE Recomp cache current (verified)");
        p.observe("STAGE Building native renderer SDK");p.observe("[5/10] Building CXX object");
        assert_eq!(p.fraction(),5.5/8.);
        p.observe("[1/10] next target");assert_eq!(p.fraction(),5.5/8.);
        p.observe("STAGE Ready");assert_eq!(p.fraction(),1.);
        p.observe("[1/10] cleanup");assert_eq!(p.fraction(),1.);
    }
    #[test]fn rejects_invalid_counts(){
        assert_eq!(compiler_units("[3/0] bad"),None);
        assert_eq!(compiler_units("[9/4] bad"),None);
        assert_eq!(compiler_units("[INFO] message"),None);
        assert_eq!(compiler_units("[2/10] Building"),Some((2,10)));
        assert_eq!(compiler_units("[ 45%] Building"),Some((45,100)));
        assert_eq!(compiler_units("[150%] invalid"),None);
    }
    #[test]fn new_build_ignores_previous_log_and_handles_partial_lines(){
        use std::io::Write;
        let path=std::env::temp_dir().join(format!("nebby-progress-{}",std::process::id()));
        std::fs::write(&path,"STAGE Ready\n").unwrap();
        let mut p=BuildProgress::new(&path);p.update(&path);assert_eq!(p.fraction(),0.);
        let mut file=std::fs::OpenOptions::new().append(true).open(&path).unwrap();
        write!(file,"STAGE Building native").unwrap();p.update(&path);assert_eq!(p.fraction(),0.);
        writeln!(file," runtime").unwrap();p.update(&path);assert_eq!(p.fraction(),0.75);
        std::fs::remove_file(path).unwrap();
    }
    #[test]fn eta_waits_for_progress_then_estimates(){
        let mut p=BuildProgress::new(Path::new("/nonexistent"));
        assert!(p.timing().contains("Estimating"));
        p.started=Instant::now()-std::time::Duration::from_secs(120);
        p.fraction=0.5;
        assert!(p.timing().contains("About 2m 0s remaining"));
    }
}
