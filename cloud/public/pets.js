const colors = [
  "#e9b367",
  "#b69175",
  "#f8e8ca",
  "#e68b56",
  "#f5f1e7",
  "#8ec7a1",
  "#405570",
  "#bba5d2",
  "#8dc96c",
  "#edaac5",
];
export function pet(ctx, p, x, y, size, t, face = "happy") {
  const k = p?.species ?? 0,
    c = colors[k] || colors[0];
  ctx.save();
  ctx.translate(x, y + Math.sin(t * 2.5) * 3);
  ctx.scale(size, size);
  const ellipse = (x, y, rx, ry, color) => {
    ctx.fillStyle = color;
    ctx.beginPath();
    ctx.ellipse(x, y, rx, ry, 0, 0, 7);
    ctx.fill();
  };
  const triangle = (a, b, c, color) => {
    ctx.fillStyle = color;
    ctx.beginPath();
    ctx.moveTo(...a);
    ctx.lineTo(...b);
    ctx.lineTo(...c);
    ctx.fill();
  };
  if ([0, 3].includes(k)) {
    triangle([-34, -22], [-31, -68], [-4, -36], c);
    triangle([34, -22], [31, -68], [4, -36], c);
  }
  if (k === 2) {
    ellipse(-19, -60, 10, 35, c);
    ellipse(19, -60, 10, 35, c);
    ellipse(-19, -62, 4, 24, "#edafbb");
    ellipse(19, -62, 4, 24, "#edafbb");
  }
  if (k === 1) {
    ellipse(-38, -13, 15, 35, "#876b55");
    ellipse(38, -13, 15, 35, "#876b55");
  }
  if (k === 4) {
    ellipse(-28, -43, 15, 15, "#364050");
    ellipse(28, -43, 15, 15, "#364050");
  }
  if (k === 5) {
    triangle([-20, 5], [-69, -17], [-45, 37], "#529c82");
    triangle([20, 5], [69, -17], [45, 37], "#529c82");
    triangle([-27, -31], [-23, -62], [-7, -35], "#f4d887");
  }
  if (k === 7) {
    triangle([-33, -20], [-34, -53], [-9, -30], c);
    triangle([33, -20], [34, -53], [9, -30], c);
  }
  if (k === 9)
    for (const side of [-1, 1])
      for (let i = 0; i < 3; i++)
        ellipse(side * 47, -30 + i * 13, 17, 5, "#ce78a6");
  if ([0, 1, 3, 5, 8].includes(k))
    ellipse(39, 30, 25, 10 + Math.sin(t * 4) * 3, c);
  ellipse(0, 23, 33, 39, c);
  ellipse(0, 29, 23, 27, k === 8 || k === 5 ? "#f1d77b" : "#fff1d8");
  ellipse(-20, 58, 15, 8, c);
  ellipse(20, 58, 15, 8, c);
  ellipse(0, -14, 40, 34, c);
  if (k === 4) {
    ellipse(-16, -16, 13, 17, "#364050");
    ellipse(16, -16, 13, 17, "#364050");
  }
  if (k === 6 || k === 7) {
    ellipse(-17, -11, 20, 25, "#fff1d8");
    ellipse(17, -11, 20, 25, "#fff1d8");
  }
  for (const side of [-1, 1]) {
    if (p?.sleeping || Math.floor(t * 10) % 43 === 0) {
      ctx.strokeStyle = "#233043";
      ctx.lineWidth = 3;
      ctx.beginPath();
      ctx.moveTo(side * 16 - 5, -15);
      ctx.lineTo(side * 16 + 5, -15);
      ctx.stroke();
    } else ellipse(side * 16, -15, 4, 6, "#233043");
    ellipse(side * 28, 0, 5, 3, "#ed96a9");
  }
  if (k === 6 || k === 7) triangle([-6, -4], [6, -4], [0, 7], "#f1ba62");
  else ellipse(0, -3, 4, 3, "#233043");
  ctx.strokeStyle = "#233043";
  ctx.lineWidth = 2;
  ctx.beginPath();
  ctx.arc(0, 4, 8, 0, Math.PI);
  ctx.stroke();
  ctx.restore();
}
