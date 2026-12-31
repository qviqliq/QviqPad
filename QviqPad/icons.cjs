// Regenerate icons.h with node and @resvg/resvg-js. Build needs only the header.
const {Resvg}=require('@resvg/resvg-js');
const glyphs=[
'M14 3H6a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V9L14 3Zm0 0v6h6M9 14h6m-3-3v6',
'M2.5 18V6a2 2 0 0 1 2-2h4.1c1.7 0 2.3 3 4 3H18a2 2 0 0 1 2 2v1M2.5 18l2.1-6.2a2 2 0 0 1 1.9-1.4h14.1a1 1 0 0 1 1 1.3l-2 6.8a2 2 0 0 1-2 1.5H4.4a2 2 0 0 1-1.9-2',
'M17.5 10.5a7 7 0 1 1-14 0 7 7 0 1 1 14 0ZM15.55 15.55 21 21',
'M3 5h18M3 11h14.5a3.5 3.5 0 0 1 0 7H12m2.8-2.8L12 18l2.8 2.8M3 18h4',
'M20.7 14.1a9 9 0 0 1-10.8-10.8 9 9 0 1 0 10.8 10.8Z',
'M5 3h10.7a2 2 0 0 1 1.42.58l3.3 3.3A2 2 0 0 1 21 8.3V19a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2ZM8 3v5h7V3M7.5 21v-6.5a1 1 0 0 1 1-1h7a1 1 0 0 1 1 1V21',
'M16.5 12a4.5 4.5 0 1 1-9 0 4.5 4.5 0 1 1 9 0ZM12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.4 1.4m11.2 11.2L19 19M5 19l1.4-1.4M17.6 6.4 19 5',
'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0ZM8 12l3 3 5-6',
'M5 15 16.5 3.5a1.5 1.5 0 0 1 2 0l2 2a1.5 1.5 0 0 1 0 2L9 19l-6 2 2-6Zm9-9 4 4',
'M14 3H6a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V9L14 3Zm0 0v6h6M8 13h8m-8 4h5',
'M6 6l12 12M18 6 6 18',
'M4 12h16M12 4v16',
'M5 9l7 7 7-7',
'M10 2.2h4l.6 2.5 2.5 1.4 2.5-.7 2 3.4-1.9 1.8v2.8l1.9 1.8-2 3.4-2.5-.7-2.5 1.4-.6 2.5h-4l-.6-2.5-2.5-1.4-2.5.7-2-3.4 1.9-1.8v-2.8L2.4 8.8l2-3.4 2.5.7 2.5-1.4ZM15.4 12a3.4 3.4 0 1 1-6.8 0 3.4 3.4 0 1 1 6.8 0Z'
]
glyphs.push(
 'M3 10a9 9 0 1 1 1.8 7.6M3 4v6h6M12 7v5l3 2',
 'M3 6h18M9 6V3h6v3M5.5 6l1 13.2A2 2 0 0 0 8.5 21h7a2 2 0 0 0 2-1.8l1-13.2M10 10v7m4-7v7'
)
glyphs.push(
'M4 5h16a1 1 0 0 1 1 1v13H3V6a1 1 0 0 1 1-1M3 9h18m-9 2v6m-3-3h6',
'M6 8V3h12v5M6 17H3V8h18v9h-3m-12-4h12v8H6zM17 10.5h1',
'M10 4H4v16h6m-1-8h12m-5-5 5 5-5 5',
'M4 5v6h6M4 11Q8 5 14 7q6 1 6 10',
'M20 5v6h-6m6 0Q16 5 10 7q-6 1-6 10',
'M8 7a3 3 0 1 1-6 0 3 3 0 1 1 6 0ZM8 17a3 3 0 1 1-6 0 3 3 0 1 1 6 0ZM7.5 8.5 21 20M7.5 15.5 21 4',
'M9 8h12v13H9zM5 16H3V3h12v2',
'M8 5H5v16h14V5h-3M8 3h8v4H8zM9 12h6m-6 4h4',
'M3 8V3h5m8 0h5v5m0 8v5h-5m-8 0H3v-5M7 7h10v10H7z',
'M12 4v16m-6-6 6 6 6-6','M12 20V4m-6 6 6-6 6 6',
'M3 8h17m-5-5 5 5-5 5M21 16H4m5-5-5 5 5 5',
'M4 20 11 4h2l7 16M7 14h10',
'M4 12h16','M4 12l5 5L20 6','M9 5l7 7-7 7'
)
let masks=glyphs.map(d=>{
 const svg='<svg xmlns="http://www.w3.org/2000/svg" width="96" height="96" viewBox="0 0 24 24"><path d="'+d+'" fill="none" stroke="#fff" stroke-width="1.85" stroke-linecap="round" stroke-linejoin="round"/></svg>';
 const raw=new Resvg(svg).render().pixels;
 return '{'+[...raw.filter((_,i)=>i%4===3)].join(',')+'}';
})
require('fs').writeFileSync('icons.h','static const unsigned char marks[][9216]={\n'+masks.join(',\n')+'\n};\n')
