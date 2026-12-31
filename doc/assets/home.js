/* home.js - What moves on the first page.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT */

const still = matchMedia("(prefers-reduced-motion: reduce)");

/* Draw a slice of lemon out of dots.  It turns fast at first, and comes to rest
   after a while.  A pointer pushes it on, and squeezes the dots under it. */
function slice(canvas) {
  const pen = canvas.getContext("2d");
  const parts = 8;
  let angle = 0.2, speed = 3, grown = still.matches ? 1 : 0;
  let size = 0, step = 7, at = null, frame = 0, last = 0;

  /* How much of a dot is at R from the middle, from 0 to 1, in direction A. */
  function weight(r, a) {
    if (r > 1) return 0;
    if (r > 0.9) return 1;
    if (r > 0.8 || r < 0.07) return 0.16;

    const turn = (((a + angle) / (2 * Math.PI)) * parts) % 1;
    const side = Math.abs(((turn + 1) % 1) - 0.5);
    const edge = (0.5 - side) * ((2 * Math.PI) / parts) * r;

    if (edge < 0.032) return 0.16;

    return 0.74 + 0.2 * Math.sin(r * 9 + side * 7);
  }

  function draw() {
    const half = size / 2, edge = half - step / 2, first = half % step;

    pen.clearRect(0, 0, size, size);
    pen.fillStyle = getComputedStyle(canvas).getPropertyValue("--line");
    pen.beginPath();

    for (let y = first; y < size; y += step)
      for (let x = first; x < size; x += step) {
        const r = Math.hypot(x - half, y - half) / edge;
        let w = weight(r, Math.atan2(y - half, x - half));

        w *= Math.min(1, Math.max(0, grown * 2 - r));

        if (at) w *= Math.min(1, 0.25 + Math.hypot(x - at.x, y - at.y) / 90);
        if (w < 0.05) continue;

        pen.moveTo(x + (w * step) / 2, y);
        pen.arc(x, y, (w * step) / 2, 0, 7);
      }

    pen.fill();
  }

  /* The speed is in radians for each second, so all screens show the same. */
  function move(now) {
    const passed = Math.min(0.1, (now - last) / 1000);

    frame = 0;
    last = now;

    if (!canvas.isConnected) return;

    angle += speed * passed;
    speed *= Math.exp(-1.4 * passed);
    grown = Math.min(1, grown + passed);
    draw();

    if (speed > 0.02 || grown < 1) wake();
  }

  function wake() {
    if (frame) return;

    /* After a rest, time begins anew. */
    if (performance.now() - last > 200) last = performance.now();

    frame = requestAnimationFrame(move);
  }

  new ResizeObserver(() => {
    const scale = devicePixelRatio || 1;

    size = canvas.clientWidth;
    step = Math.max(4, size / 60);
    canvas.width = canvas.height = size * scale;
    pen.scale(scale, scale);
    draw();
  }).observe(canvas);

  new MutationObserver(draw).observe(document.body, {
    attributeFilter: ["data-md-color-scheme"],
  });

  if (still.matches) return;

  canvas.addEventListener("pointermove", (e) => {
    at = { x: e.offsetX, y: e.offsetY };
    speed = Math.min(2, speed + 0.08);
    wake();
  });
  canvas.addEventListener("pointerleave", () => {
    at = null;
    wake();
  });
  wake();
}

/* Let each of ALL rise when it comes into sight, those of a row in turns. */
function rises(all) {
  const sight = new IntersectionObserver((seen) => {
    for (const { target, isIntersecting } of seen)
      if (isIntersecting) {
        target.classList.replace("home-waits", "home-seen");
        sight.unobserve(target);
      }
  });

  all.forEach((x, i) => {
    x.style.setProperty("--turn", i);
    x.classList.add("home-waits");
    sight.observe(x);
  });
}

/* Pages come without a new start of the script, so look at each. */
document$.subscribe(() => {
  const home = document.querySelector(".home");

  if (!home) return;

  slice(home.querySelector("canvas"));
  rises(home.querySelectorAll(".cards li, .tabbed-set"));
});
