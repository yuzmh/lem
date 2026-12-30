// Moves five planets in 5 million steps, with structs of f64.

#[derive(Copy)]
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

            b[i].vx = b[i].vx - dx * mj;
            b[i].vy = b[i].vy - dy * mj;
            b[i].vz = b[i].vz - dz * mj;
            b[j].vx = b[j].vx + dx * mi;
            b[j].vy = b[j].vy + dy * mi;
            b[j].vz = b[j].vz + dz * mi;
        }
    }

    for p in &mut *b {
        p.x = p.x + dt * p.vx;
        p.y = p.y + dt * p.vy;
        p.z = p.z + dt * p.vz;
    }
}

fn main() -> i32 {
    let mut b = [Body {
        x: 0.0,
        y: 0.0,
        z: 0.0,
        vx: 0.0,
        vy: 0.0,
        vz: 0.0,
        mass: 39.0,
    }; 5];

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

    for i in 0..5_000_000 {
        step(&mut b, 0.001);
    }

    if b[0].x == b[0].x {
        0
    } else {
        1
    }
}
