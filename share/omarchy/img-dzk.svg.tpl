<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">
  <title>img-dzk</title>
  <desc>A dark viewfinder frame with four accent crop brackets framing a recessed landscape with twin mountains and a glowing sun.</desc>
  <defs>
    <linearGradient id="main" x1="0" y1="0" x2="1" y2="1">
      <stop stop-color="{{ icon_main }}"/>
      <stop offset="1" stop-color="{{ icon_main_end }}"/>
    </linearGradient>
  </defs>
  <g transform="translate(256 256) scale(1.2) translate(-256 -256)">
    <!-- Outer body card with hard drop shadow -->
    <rect x="72" y="72" width="368" height="368" rx="44" fill="{{ icon_shadow }}" transform="translate(0 9)"/>
    <rect x="72" y="72" width="368" height="368" rx="44" fill="{{ icon_body }}" stroke="{{ icon_edge }}" stroke-width="3"/>
    <!-- Recessed inner viewfinder viewport (dark in both dark and light themes) -->
    <rect x="150" y="150" width="212" height="212" rx="22" fill="{{ icon_contrast }}"/>
    <!-- Four accent viewfinder/crop corner brackets -->
    <path d="M118 182 V118 H182 M330 118 H394 V182 M394 330 V394 H330 M182 394 H118 V330" fill="none" stroke="{{ icon_shadow }}" stroke-width="20" stroke-linecap="round" stroke-linejoin="round" transform="translate(0 6)"/>
    <path d="M118 182 V118 H182 M330 118 H394 V182 M394 330 V394 H330 M182 394 H118 V330" fill="none" stroke="url(#main)" stroke-width="20" stroke-linecap="round" stroke-linejoin="round"/>
    <!-- Sun -->
    <circle cx="206" cy="204" r="22" fill="{{ icon_shadow }}" transform="translate(0 5)"/>
    <circle cx="206" cy="204" r="22" fill="{{ icon_mark }}"/>
    <!-- Twin mountains clipped cleanly to inner viewport bounds without clipPath -->
    <path d="M230 348 L294 264 L348 334 V336 A12 12 0 0 1 336 348 Z" fill="{{ icon_ink }}"/>
    <path d="M164 336 V324 L224 248 L302 348 H176 A12 12 0 0 1 164 336 Z" fill="{{ icon_paper }}"/>
  </g>
</svg>
