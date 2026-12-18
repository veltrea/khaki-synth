# DESIGN.md — veltrea MPC plugin pages

Design system for the GitHub Pages sites of veltrea's MPC plugins
(Khaki Synth, the MPC setup guide, and later plugins).
Base: the Raycast analysis on getdesign.md (near-black canvas, hairline borders,
no shadows). Added: one accent color per site, used like a hardware LED.

## Mood

A dark pro-audio tool. Flat panels on a near-black chassis, 1px hairlines,
small uppercase monospace labels like the printing on a synth panel.
The MPC screenshots are dark too, so they sit on the page without a frame of white.

## Colors

| Role | Value |
|---|---|
| Canvas (page) | `#07080a` |
| Panel (cards, code blocks) | `#0d0d0d` |
| Raised (inline code, header) | `#121212` |
| Hairline border | `#242728` |
| Strong border | `rgba(255,255,255,0.16)` |
| Headline text | `#f4f4f6` |
| Body text | `#cdcdcd` |
| Muted text (captions, footer) | `#9c9c9d` |
| Accent, Khaki Synth | `#d4c08a` (khaki) |
| Accent, MPC setup guide | `#ff5757` (MPC red) |

Rules:
- One accent per site. It appears only on: the LED dot in the header,
  the 2px stripe under the header, link underlines, list markers,
  the left bar of blockquotes, and step numbers.
- No other colors on the page chrome. No gradients except the header stripe.
- No drop shadows. Depth comes from the canvas → panel → raised ladder.

## Typography

- Text: Inter, then the OS Japanese sans (`Hiragino Sans`, `Yu Gothic UI`,
  `Noto Sans JP`), then `system-ui`.
- Labels and code: JetBrains Mono, then `ui-monospace`.
- Sizes are standard web sizes. Do not enlarge them.

| Token | Size / weight / line-height |
|---|---|
| Page title (h1) | 36px / 600 / 1.25 |
| Section (h2) | 22px / 600 / 1.4 |
| Subsection (h3) | 18px / 600 / 1.4 |
| Body | 16px / 400 / 1.8 (Japanese needs the extra height) |
| Small, captions | 14px / 400 / 1.6 |
| Header label | 12px mono / 500 / uppercase / 0.12em tracking |

## Layout

- Content column 760px max, centered, 24px side padding.
- Header 56px, raised surface, 1px hairline bottom, 2px accent stripe.
- Section gap: h2 gets 56px above it and a hairline rule.
- Spacing scale: 4, 8, 12, 16, 24, 32, 56.

## Components

- **Header**: LED dot (8px circle, accent, soft glow) + site name in the
  mono label style. Right side: "GitHub" link in the same label style.
- **Links**: headline-white text, 1px accent underline offset 3px.
  Hover: text turns accent.
- **Images (screenshots)**: block, full column width at most,
  1px hairline border, 10px radius, 24px vertical margin.
- **Inline code**: raised fill, 1px hairline, 4px radius, mono 0.875em.
- **Code blocks**: panel fill, 1px hairline, 10px radius, 16px padding.
- **Ordered lists**: numbers in mono, accent color.
- **Blockquote / note**: panel fill, 3px accent left bar, 16px padding.
- **Tables**: hairline grid, raised header row, mono header labels.
- **Footer**: muted small text, hairline top border.
