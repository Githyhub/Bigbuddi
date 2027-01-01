# Zoom Rooms UI Reference

The official Zoom Rooms Windows interface has three distinct visual modes in the supplied photos: a wallpaper lobby with a central action card, a light settings dialog over a dimmed lobby, and a dark meeting canvas with floating controls. These notes record the visible UI in all 20 photos supplied on October 30, 2026, as a reference for OpenZoom development.

The captured room is **Unlicensed room**. The About screen shows **7.2.0 (8375)**. This is a photo-based inventory of that configuration; it does not establish all features of an activated room. Photo filenames in this document omit the shared `20261030_` prefix and `.heic` extension.

## Overall visual design

- Fullscreen appliance presentation, with no Windows taskbar or ordinary window title bar visible.
- Lobby background: a nighttime San Francisco city and bridge photograph, with blue fog and dark sky. The photograph fills the viewport.
- Large areas of empty space surround the main controls. Controls are grouped into cards, dialogs, and popovers.
- Blue is the primary selection and action color. Orange distinguishes the lobby Test meeting action. Red marks Reboot, Exit, a high-memory warning, and the exit accent on Leave. Green marks the meeting shield/check status icon.
- Rounded corners appear on the lobby card, action tiles, settings window, primary buttons, toolbar, and meeting popovers.
- Settings use a light surface, dark primary text, gray secondary text, thin separators, outline icons, and blue selected navigation rows with white text.
- Meeting controls use translucent charcoal surfaces, white outline icons, and small labels beneath the icons.
- A sans serif font is used throughout. Exact font family, color values, opacity, spacing, and corner radii cannot be measured reliably from these photographs. The warm tint of the settings surface may include camera white balance and display effects.

Approximate proportions relative to the photographed app viewport: the lobby card occupies about 60% of the width and slightly more than half the height; the settings dialog about 60% of the width and 85% of the height. The settings sidebar takes roughly one-third of the dialog width. The meeting toolbar spans about 40% of the viewport width. These are visual estimates, not implementation dimensions.

## Lobby

Photos: `110911`, `111013`.

- Top left: **Unlicensed room** in small text.
- Top right: **Pairing code** followed by a spaced uppercase code.
- Bottom center: large white Zoom wordmark.
- Center: a wide card divided into two roughly equal vertical sections, with rounded outer corners and a straight internal boundary.
- Left section: opaque light background; large time with a smaller AM suffix; date below; blue **Sign in** button beneath the date. The captured dates read Friday, October 30, and the time changes from 11:09 AM to 11:10 AM.
- Right section: translucent dark navy background, with three evenly spaced rounded-square tiles in a horizontal row. Each has a large white icon and a white label below.

| Action | Tile | Icon |
| --- | --- | --- |
| Test meeting | Orange | Video camera |
| Join | Blue | Plus inside a rounded square |
| Whiteboard | Blue | Pen |

Photo `111013` shows a compact dark **Starting meeting...** overlay with a spinner across the center of the lobby card. The lobby remains visible behind it.

## Settings shell and navigation

Photos: `110916` through `111006`.

The rounded settings dialog overlays a darkened version of the lobby. A centered **Settings** title sits above the content, with a circular X close button at the upper right. A vertical divider separates sidebar navigation from the content pane.

Sidebar order:

1. General
2. Microphone
3. Speaker
4. Camera
5. Displays
6. Statistics
7. Network
8. Help
9. About

Microphone, Speaker, and Camera show the current device beneath their labels. Long audio device names truncate with an ellipsis. Network shows **Connected** as secondary text. The sidebar scrolls: General is out of view when About is selected, and About is partially clipped in some earlier photos.

Selected rows use a broad blue background with white text and icon. The content pane uses left-aligned labels, right-aligned values or controls, thin horizontal row dividers, and generous blank space. No global Save or Apply button is visible; the photos alone do not establish when changes persist.

### General

Photo: `110916`.

- **Room name** with **Unlicensed room** right-aligned.
- **Domain** with **zoom.us** and a right chevron.
- **Reboot** and **Exit** as separate red text actions.

### Microphone

Photo: `110928`.

- **Volume** slider across the top, with low/high speaker symbols, a circular handle, and **100%** at the right.
- Blue **Test microphone** button below the slider.
- **Source** list with a checkmark on **Headset (Nothing Headphone (a)) (Default)** and a circular ellipsis button at its right.
- Alternate source: **Microphone Array (AMD Audio Device)**.
- **Advanced** section containing **Echo cancellation** and **Noise suppression**, both shown with blue toggles in the on position.
- Echo cancellation helper text explains reducing echo heard by participants and excludes cancellation built into external hardware.
- Noise suppression helper text explains reducing background noise and excludes suppression built into external hardware.
- **Auto** appears below with a checkmark and text indicating automatic noise suppression adjustment; the remaining content is clipped at the bottom.

### Speaker

Photo: `110931`.

- Volume slider, endpoint speaker symbols, circular handle, and **53%**.
- Blue **Test speaker** button.
- **Source** list: monitor/HDMI audio labeled **1 - B246HL (AMD High Definition Audio Device)**; selected **Headphones (Nothing Headphone (a)) (Default)**; and **Speaker (Realtek(R) Audio)**.
- Selected source is identified by a checkmark.
- **Advanced → Spatial audio**, shown off with a gray toggle.
- Helper text refers to configuring Arrange displays through the Zoom Rooms controller and matching display orientation to left/right speaker placement.

### Camera

Photo: `110933`.

- **Source** heading.
- Selected **HP Wide Vision 5MP Camera (Default)** with a checkmark.
- Alternate **OBS Virtual Camera**.
- Blue **Rename** action right-aligned on each source row.
- No live camera preview is visible in this captured pane.

### Displays

Photo: `110936`.

The content pane contains a blue **Start multiple screens touch calibration** action near the top, with otherwise empty space in the captured view.

### Statistics

Photos: `110939`, `110947`, `110951`.

- Top tabs: **Overall**, **Audio**, **Video**, **Screen sharing**, and an ellipsis overflow control.
- Overall is selected, using a subtle rounded highlight. A red dot appears beside its label.
- Upper metrics form two columns: CPU and memory. Each shows Zoom Rooms usage separately from overall system usage.
- Thin horizontal meters visualize usage. Blue indicates normal readings; red indicates the high-memory reading, which also has an exclamation symbol and **High** text.
- Storage uses a wide horizontal blue meter and a used/total value.
- Scrolling reveals a table of **Bandwidth**, **Network type**, **Proxy**, **Connection type**, **Data center**, **Encryption**, **Graphics card**, **Driver version**, and **Utilization**.
- Several connection fields contain dashes in this lobby state. The graphics card reads AMD Radeon TM Graphics.
- The tab strip and sidebar remain visible as lower metrics appear, suggesting that the content area scrolls independently. Actual scrolling behavior was not exercised.

The photographed overall memory warning reads 13.76 GB, while the Zoom Rooms process reads 217 MB. The red warning therefore reflects overall system memory usage in this capture, rather than evidence that Zoom Rooms itself consumes that amount.

### Network

Photo: `110953`.

- **Ethernet** with **Connected** right-aligned.
- **Wi-Fi** with a blue on toggle.
- Selected wireless network row with a left checkmark and right-side lock, signal-strength, and circular ellipsis icons.
- Large empty area beneath the network list.

### Help and advanced diagnostics

Photos: `110957`, `110959`, `111001`.

The captures move from Network to a separate dialog titled **Advanced diagnostics**. The exact control used to open it is not pictured. It uses the same light dialog treatment, centered title, circular X, left navigation, and right content pane, with denser and smaller content than ordinary settings.

Under **Diagnostic Tool**, the sidebar contains **Smart test** and **Advanced test**. **Settings** sits at the bottom left. The selected item uses a blue row.

Smart test has four stacked bordered cards:

| Card | Visible purpose and test labels |
| --- | --- |
| Network test | Measure network performance and identify issues; Network information, MTR, Service status |
| Meeting test | Test web service, real-time service, and recent or simulated meeting statistics; DNS, Proxy, TLS, Web API, ZC, MMR, Statistics |
| Mesh test | Evaluate Mesh performance for recent webinars or meetings; Mesh |
| Ping test | Verify product-link status; Ping and HTTP(S) status |

Advanced test has an instruction banner about testing a specific host by domain or IP address, followed by a single horizontal form: host input with an X clear control, **Select test type** dropdown, and blue **Start test** button. No results are displayed.

Diagnostics Settings shows a **Diagnostics data** section and blue **Export data** link.

### About

Photo: `111006`.

- **App version**: **7.2.0 (8375)**.
- **Chromium version**: **156.0.4314.50**.
- Blue **Privacy Statement** and **Open source software** links.
- Values align to the right, and separators divide the rows.

## Meeting canvas and toolbar

Photos: `111017`, `111020`, `111023`, `111030`, `111033`.

- Nearly black fullscreen background replaces the lobby wallpaper.
- Large centered white outline camera/person symbol with a diagonal slash indicates the captured video-off state.
- Upper left: small circled information icon.
- Upper right: green shield with a checkmark. Its tooltip and detailed meaning are not shown.
- Bottom left: small **Unlicensed room** name tag on a dark backing.
- Bottom center: compact floating charcoal toolbar with rounded corners. It sits just above the bottom edge rather than stretching across the screen.
- Each toolbar action has a white outline icon above a small label. Thin vertical separators appear after Video and before Leave.

Toolbar order is **Audio → Video → Share → View → Whiteboard → React → More → Leave**. Leave uses a red door accent. Share appears subdued in the captured state. No active video gallery or shared content is shown.

### Meeting information

Photo: `111020`.

A dark rounded panel appears at the upper left under the information icon. It contains the meeting title, invite link, blue **Join by laptop** link, Meeting ID, Passcode, Host, and a wide outlined **View all meeting info** button. The canvas and toolbar remain visible. Meeting credentials are intentionally not transcribed into these notes.

### More menu

Photo: `111023`.

A dark rounded popover sits immediately above the right side of the toolbar. Six icon actions form a three-column, two-row grid:

| First row | Second row |
| --- | --- |
| Camera mode | Chat |
| Switch camera | Captions |
| Participants (1) | Settings |

A divider separates the grid from a horizontal volume slider with speaker symbols at both ends. The slider handle is near the middle. Some camera actions appear subdued in this capture.

### React menu

Photo: `111030`.

- Dark rounded popover above React.
- First row: six emoji reactions, including a hand/clap symbol, thumbs up, laughing face, surprised face, heart, and celebration, followed by an ellipsis for more.
- Second row: **Yes**, **No**, **Slower**, **Faster**, and **Away**, each with a colored symbol and a label beneath.
- **Raise hand** action beneath the reaction rows.
- Lighter rounded footer strip containing **Animate emojis**, an off-position switch, and a circled question-mark help icon.

### View menu

Photo: `111033`.

- Dark rounded popover above View, with centered **View** title.
- Instruction: **Select the display that you want to change**.
- Two outlined display tiles labeled **1** and **2**, side by side.
- Lower rounded group containing **Show non-video participants** and **Hide self view**, separated by a thin line.
- A large **2** appears at the upper left of the canvas, consistent with display identification. Its duration and trigger are not established by the still photo.
- A toast overlapping the menu reads **Participant screen sharing was disabled**. It is separate transient feedback, not a View menu option.

## UI observations relevant to implementation

Keep the lobby, settings, and meeting as distinct layouts. The lobby emphasizes a small number of large entry actions; settings put detailed configuration in a stable sidebar shell; meetings keep most of the display available for content and reveal secondary controls in popovers.

Reusable components suggested by the visible design include an icon-and-label action tile, a settings sidebar row with optional subtitle, a settings value row, a selectable source row with checkmark and trailing action, a slider with endpoint icons and percentage, a label/helper-text/toggle row, a diagnostic card, a floating toolbar item, and a dark popover shell.

There are visible usability tradeoffs to consider when using this as a reference:

- The large video-off symbol dominates the meeting canvas while toolbar labels remain small.
- Device names truncate in the sidebar, so full identification depends on the source list.
- Lower sidebar entries and some microphone content are clipped until scrolling.
- Diagnostics are substantially denser than the room's primary UI.
- The View screenshot shows a toast obscuring the popover title.
- State indicators combine color with symbols, text, or checkmarks in several places: selected devices, high memory, connected network, and the green shield.

## Photo index

Viewable JPEG copies and the original HEIC files are stored in [the repository photo collection](reference/zoom-rooms/2026-10-30/README.md). The collection preserves all 20 supplied photos and includes a screen index.

| Photo | Visible screen |
| --- | --- |
| 110911 | Lobby |
| 110916 | Settings General |
| 110928 | Settings Microphone |
| 110931 | Settings Speaker |
| 110933 | Settings Camera |
| 110936 | Settings Displays |
| 110939 | Statistics Overall upper metrics |
| 110947 | Statistics Overall middle rows |
| 110951 | Statistics Overall lower rows |
| 110953 | Settings Network |
| 110957 | Advanced diagnostics Smart test |
| 110959 | Advanced diagnostics Advanced test |
| 111001 | Advanced diagnostics Settings |
| 111006 | Settings About |
| 111013 | Lobby with Starting meeting overlay |
| 111017 | Meeting canvas and toolbar |
| 111020 | Meeting information panel |
| 111023 | More menu |
| 111030 | React menu |
| 111033 | View menu and sharing-disabled toast |

## Remaining coverage

These photos do not show Sign in, Join entry, passcode entry, lobby Whiteboard, in-meeting Whiteboard, audio/video menus, screen sharing selection, camera mode, camera switching, participant list, chat, captions, in-meeting settings, Leave confirmation, or the Audio/Video/Screen sharing statistics tabs. They also do not show an activated room's lobby, scheduled meetings, live participant video, or diagnostic results. Exact click targets, keyboard navigation, hover/focus states, animations, and persistence behavior require direct interaction or additional captures.
