// Moves five bodies for 5 million steps: f64 arithmetic on an array of structs.

#[derive(Clone, Copy, Default)]
struct Body {
    x: f64,
    y: f64,
    z: f64,
    vx: f64,
    vy: f64,
    vz: f64,
    mass: f64,
}

fn step(b: &mut [Body; 5], dt: f64) {
    for i in 0..5 {
        for j in i + 1..5 {
            let dx = b[i].x - b[j].x;
            let dy = b[i].y - b[j].y;
            let dz = b[i].z - b[j].z;
            let d2 = dx * dx + dy * dy + dz * dz;
            let mag = dt / (d2 * d2.sqrt());
            let mi = b[i].mass * mag;
            let mj = b[j].mass * mag;

            b[i].vx -= dx * mj;
            b[i].vy -= dy * mj;
            b[i].vz -= dz * mj;
            b[j].vx += dx * mi;
            b[j].vy += dy * mi;
            b[j].vz += dz * mi;
        }
    }

    for p in b {
        p.x += dt * p.vx;
        p.y += dt * p.vy;
        p.z += dt * p.vz;
    }
}

fn energy(b: &[Body; 5]) -> f64 {
    let mut e = 0.0;

    for (i, p) in b.iter().enumerate() {
        e += 0.5 * p.mass * (p.vx * p.vx + p.vy * p.vy + p.vz * p.vz);

        for q in &b[i + 1..] {
            let (dx, dy, dz) = (p.x - q.x, p.y - q.y, p.z - q.z);

            e -= p.mass * q.mass / (dx * dx + dy * dy + dz * dz).sqrt();
        }
    }

    e
}

fn main() {
    let mut b = [Body::default(); 5];

    b[0].mass = 39.0;

    for i in 1..5 {
        let f = i as f64;

        b[i] = Body {
            x: 5.0 * f,
            y: 1.0 - f,
            z: 0.1 * f,
            vx: 0.6,
            vy: 2.8 / f,
            vz: 0.02,
            mass: 0.03 / f,
        };
    }

    let before = energy(&b);

    for _ in 0..5_000_000 {
        step(&mut b, 0.001);
    }

    let kept = (energy(&b) - before).abs() < 1e-3 * before.abs();

    std::process::exit(!kept as i32);
}
