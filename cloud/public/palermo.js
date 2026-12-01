// Playful architectural illustrations, drawn locally without maps or geolocation.
export const places = ["Quattro Canti", "Teatro Massimo", "Cattedrale di Palermo"];
export const moments = [
  ["Ascoltiamo l’acqua delle fontane.", "Giriamo in tondo nella piazza!"],
  ["Un piccolo inchino davanti al teatro.", "Facciamo due passi a ritmo di musica."],
  ["Guardiamo le torri, mano nella zampetta.", "Una pausa tra le palme e i fiori."],
];
export function drawPalermo(c, place, t, variation = 0) {
  const warm = variation % 2;
  const sky = c.createLinearGradient(0, 0, 0, 300);
  sky.addColorStop(0, warm ? "#c9b9e8" : "#a9dbe9");
  sky.addColorStop(1, warm ? "#ffe0b7" : "#f6edcb");
  c.fillStyle = sky; c.fillRect(0, 0, 480, 360);
  const rect = (x,y,w,h,color) => { c.fillStyle=color;c.fillRect(x,y,w,h); };
  const circle = (x,y,r,color) => {c.fillStyle=color;c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fill();};
  const tri = (x,y,w,h,color) => {c.fillStyle=color;c.beginPath();c.moveTo(x,y);c.lineTo(x+w/2,y-h);c.lineTo(x+w,y);c.closePath();c.fill();};
  const arch = (x,y,w,h) => {rect(x,y,w,h,"#8c6d64");circle(x+w/2,y,w/2,"#8c6d64");};
  circle(398,64,27,"#ffe49a");
  for(let i=0;i<3;i++) {let x=(t*7+i*177)%570-45;circle(x,47+i*18,15,"#ffffffa0");circle(x+18,44+i*18,21,"#ffffffa0");}
  rect(0,240,480,120,"#e1c5a5");
  c.strokeStyle="#ba9e83";c.lineWidth=1;
  for(let y=260;y<360;y+=25){c.beginPath();c.moveTo(0,y);c.lineTo(480,y);c.stroke();}
  for(let x=-240;x<720;x+=65){c.beginPath();c.moveTo(240+(x-240)*.25,240);c.lineTo(x,360);c.stroke();}
  if(place===0) {
    for(let side=0;side<2;side++) {
      let x=side?315:5;rect(x,76,160,169,"#d6b68e");
      for(let row=0;row<3;row++) {
        rect(x-4,99+row*48,168,8,"#f5dfb6");
        for(let col=0;col<3;col++) {rect(x+13+col*50,103+row*48,7,40,"#f1d8ad");arch(x+27+col*47,119+row*48,14,19);}
      }
      tri(x-3,77,167,24,"#e9cda3");
    }
    circle(240,238,25,"#b7a3a3");rect(209,239,62,8,"#f0dbc3");rect(236,210,8,27,"#d5b58e");
    c.strokeStyle="#80c5d5";c.lineWidth=3;
    for(let n=0;n<5;n++){c.beginPath();c.moveTo(240,208);c.quadraticCurveTo(219+n*10,183+Math.sin(t*4+n)*5,214+n*13,238);c.stroke();}
  } else if(place===1) {
    rect(69,147,342,94,"#d7ad86");rect(147,92,186,149,"#edcba0");
    circle(240,104,56,"#9c887b");rect(175,110,130,14,"#f0d0a5");
    tri(115,155,250,58,"#e8c195");tri(147,148,186,37,"#c29b77");
    rect(115,151,250,10,"#fae1b7");
    for(let i=0;i<6;i++){rect(134+i*36,165,12,63,"#ffe7bd");rect(130+i*36,162,20,6,"#f8d3a6");}
    for(let i=0;i<4;i++)rect(112-i*12,229+i*7,256+i*24,6,"#efd3ad");
    for(let x of [79,397]){circle(x,238,11,"#b18e72");rect(x-14,247,29,10,"#c5a084");}
    c.fillStyle="#936092";c.font="24px system-ui";
    for(let i=0;i<3;i++)c.fillText("♪",85+i*150,120+Math.sin(t*2+i)*10);
  } else {
    rect(64,158,352,85,"#d9b58e");rect(157,129,165,114,"#efd1a3");
    circle(270,129,33,"#a99280");rect(234,130,72,10,"#f4d5ab");
    for(let x of [66,120,340,396]){rect(x,99,19,145,"#e4c394");tri(x-4,100,27,37,"#be986e");rect(x+5,132,8,21,"#987653");}
    for(let x=172;x<322;x+=30)arch(x,198,16,42);
    for(let x=170;x<325;x+=22)tri(x,157,18,14,"#f8dfb4");
    for(let x of [36,441]){rect(x-3,205,6,63,"#9b7955");c.strokeStyle="#6c9667";c.lineWidth=8;
      for(let n=-2;n<=2;n++){c.beginPath();c.moveTo(x,211);c.quadraticCurveTo(x+n*15,171,x+n*20,203);c.stroke();}}
  }
  for(let n=0;n<6;n++)circle(20+n*83,329+Math.sin(t*2+n)*3,3,n%2?"#d986ab":"#f2db77");
  // A pair of birds changes height as the pet explores each place.
  c.strokeStyle="#746a81";c.lineWidth=2;
  for(let n=0;n<2;n++){let x=(t*21+n*57)%520-20,y=66+n*17;c.beginPath();c.moveTo(x-7,y-3*Math.sin(t*6));c.lineTo(x,y);c.lineTo(x+7,y-3*Math.sin(t*6));c.stroke();}
}
