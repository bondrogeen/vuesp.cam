// Save a frame to /photos when a UDP packet arrives.
// Resolution: 0 QQVGA, 1 QVGA, 2 CIF, 3 VGA,
// 4 SVGA, 5 HD, 6 SXGA, 7 UXGA.
on('udp', (peer, type, size) => {
  $u0 = photo(DEF_CAM_HD);
  if ($u0 == 1) {
    log('photo saved');
  } else {
    log('photo failed');
  }
});
