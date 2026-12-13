export interface BytecodeExample {
  readonly name: string;
  readonly source: string;
}

// Ready-to-compile sources for the bytecode studio. Names use the same
// lowercase format as the device script pack. The ESP32-CAM exposes no user
// GPIO ports, so the examples avoid `$p*` writes.
export const BYTECODE_EXAMPLES: readonly BytecodeExample[] = [
  {
    name: 'boot',
    source: `log('boot', $info.firmware);
log('boot done');
`,
  },
  {
    name: 'time',
    source: `on('time', (hours, minutes) => {
  log('time', hours, minutes);
});
`,
  },
  {
    name: 'counter',
    source: `$u0 = 1;
while ($u0 <= 5) {
  log('counter', $u0);
  $u0 = $u0 + 1;
  wait(1s);
}
log('done');
`,
  },
  {
    name: 'expressions',
    source: `$u0 = 7;
$u1 = 3;
log('sum', $u0 + $u1, 'mul', $u0 * $u1, 'mod', $u0 % $u1);
$s0 = 'Vuesp';
log('text', $s0, 'len', len($s0));
`,
  },
  {
    name: 'array',
    source: `$a0 = [1, 2, 3];
log('len', len($a0), 'first', get($a0, 0));
set($a0, 0, 10);
log('new', get($a0, 0));
`,
  },
  {
    name: 'info',
    source: `log('info', $info.firmware, $info.date);
$info.date = 1700000000;
log('date', $info.date);
`,
  },
  {
    name: 'photo',
    source: `// Save the current frame to /photos.
// Resolution: 0 QQVGA, 1 QVGA, 2 CIF, 3 VGA,
// 4 SVGA, 5 HD, 6 SXGA, 7 UXGA.
on('udp', (peer, type, size) => {
  $u0 = photo(5); // 5 = HD 1280×720
  if ($u0 == 1) {
    log('photo saved');
  } else {
    log('photo failed');
  }
});
`,
  },
  {
    name: 'heartbeat',
    source: `// Periodic log message; the camera has no user GPIO to toggle.
$u0 = 0;

while (1) {
  $u0 = $u0 + 1;
  log('beat', $u0);
  wait(1s);
}
`,
  },
  {
    name: 'chain',
    source: `call('info');
call('counter');
`,
  },
];
