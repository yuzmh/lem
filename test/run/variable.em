// Statics that can change.

struct State {
    count: u32,
    all: [u8; 4],
}

static mut N: u32 = 5;
static mut STATE: State = State { count: 0, all: [1, 2, 3, 4] };
static mut LARGE: [u16; 5000] = [7; 5000];

fn add(by: u32) {
    #[unsafe(mem)]
    N += by;
}

fn change(s: &mut State) {
    s.count += 1;
    s.all[3] = 9;
}

fn read() -> u32 {
    #[unsafe(mem)]
    N
}

#[test]
fn numbers() {
    #[unsafe(mem)]
    {
        let before = N;

        add(2);

        let after = N;

        assert!(before == 5 && after == 7 && read() == 7);
        N = 1;
        assert!(read() == 1);

        let at = &mut N as *mut u32;

        at.write(8);
        assert!(N == 8 && read() == 8);
    }
}

#[test]
fn parts() {
    #[unsafe(mem)]
    {
        STATE.all[0] = 5;
        change(&mut STATE);
        change(&mut STATE);
        assert!(STATE.count == 2 && STATE.all == [5, 2, 3, 9]);

        LARGE[4999] = 1;
        assert!(LARGE[4998] == 7 && LARGE[4999] == 1);
    }
}
