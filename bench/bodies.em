// Moves five bodies for 5 million steps: f64 arithmetic on an array of structs.

extern "C" {
    #[pure, no_alloc, no_panic]
    fn sqrt(x: f64) -> f64;
}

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

fn root(x: f64) -> f64 {
    #[unsafe(ffi)]
    sqrt(x)
}

fn step(b: &mut [Body; 5], dt: f64) {
    for i in 0..5 {
        for j in i + 1..5 {
            let dx = b[i].x - b[j].x;
            let dy = b[i].y - b[j].y;
            let dz = b[i].z - b[j].z;
            let d2 = dx * dx + dy * dy + dz * dz;
            let mag = dt / (d2 * root(d2));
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

    for p in &mut *b {
        p.x += dt * p.vx;
        p.y += dt * p.vy;
        p.z += dt * p.vz;
    }
}

fn energy(b: &[Body; 5]) -> f64 {
    let mut e = 0.0;

    for i in 0..5 {
        let p = &b[i];

        e += 0.5 * p.mass * (p.vx * p.vx + p.vy * p.vy + p.vz * p.vz);

        for j in i + 1..5 {
            let dx = p.x - b[j].x;
            let dy = p.y - b[j].y;
            let dz = p.z - b[j].z;

            e -= p.mass * b[j].mass / root(dx * dx + dy * dy + dz * dz);
        }
    }

    e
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

    let before = energy(&b);

    for i in 0..5_000_000 {
        step(&mut b, 0.001);
    }

    let moved = energy(&b) - before;

    if moved * moved < 1e-6 * before * before {
        0
    } else {
        1
    }
}
