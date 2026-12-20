#undef NDEBUG
#include <cassert>
#include <chrono>
#include <optional>
#include <string>

#include "cfa635/packet.h"
#include "media-panel.h"
#include "media/now-playing.h"

using lcdn::Marquee;
using lcdn::MediaPanel;
using lcdn::cfa635::Key;
using lcdn::cfa635::KeyEvent;
using lcdn::media::Command;
using lcdn::media::FormatTime;
using lcdn::media::MediaSummary;
using lcdn::media::NowPlaying;
using lcdn::media::PlaybackState;
using lcdn::media::PlayerName;
using lcdn::media::PositionAt;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

const MediaPanel::Clock::time_point kStart{seconds{1000}};

NowPlaying Song() {
  return NowPlaying{
      .app_id = "Spotify.exe",
      .title = "Halo",
      .artist = "Beyonc\xC3\xA9",
      .album = "I Am... Sasha Fierce",
      .state = PlaybackState::kPlaying,
      .position = milliseconds{83'000},
      .duration = milliseconds{225'000},
      .as_of = kStart,
      .can_play_pause = true,
      .can_next = true,
      .can_previous = true,
  };
}

void TestPlayerName() {
  assert(PlayerName("Spotify.exe") == "Spotify");
  assert(PlayerName("spotify.EXE") == "Spotify");
  assert(PlayerName("C:\\Apps\\vlc.exe") == "Vlc");
  assert(PlayerName("Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic") ==
         "ZuneMusic");
  assert(PlayerName("SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify") ==
         "Spotify");
  assert(PlayerName("Chrome") == "Chrome");
  assert(PlayerName("") == "Media");
  assert(PlayerName(".exe") == "Media");
}

void TestPositionAndTime() {
  NowPlaying song = Song();
  // Playing: it moves on, and stops at the end.
  assert(PositionAt(song, kStart) == milliseconds{83'000});
  assert(PositionAt(song, kStart + seconds{10}) == milliseconds{93'000});
  assert(PositionAt(song, kStart + seconds{1000}) == milliseconds{225'000});
  // A clock behind the report doesn't move it back.
  assert(PositionAt(song, kStart - seconds{5}) == milliseconds{83'000});
  // Paused: it stays.
  song.state = PlaybackState::kPaused;
  assert(PositionAt(song, kStart + seconds{10}) == milliseconds{83'000});
  // Unknown length: no end to stop at.
  song.state = PlaybackState::kPlaying;
  song.duration.reset();
  assert(PositionAt(song, kStart + seconds{1000}) == milliseconds{1'083'000});
  song.position.reset();
  assert(!PositionAt(song, kStart));

  assert(FormatTime(milliseconds{0}) == "0:00");
  assert(FormatTime(milliseconds{187'999}) == "3:07");
  assert(FormatTime(milliseconds{3'723'000}) == "1:02:03");
}

void TestSummary() {
  assert(MediaSummary(std::nullopt) == "Nothing playing");
  NowPlaying song = Song();
  assert(MediaSummary(song) == "Spotify: Halo - Beyonc\xC3\xA9");
  song.artist.clear();
  assert(MediaSummary(song) == "Spotify: Halo");
  song.title.clear();
  assert(MediaSummary(song) == "Spotify: playing");
  song.state = PlaybackState::kPaused;
  assert(MediaSummary(song) == "Spotify: paused");
  song.state = PlaybackState::kStopped;
  assert(MediaSummary(song) == "Spotify: stopped");
}

void TestMarquee() {
  // Text that fits doesn't move.
  assert(Marquee("Short", 8, seconds{100}) == "Short   ");
  // Longer text holds, then scrolls one character a step, with a gap before
  // its start comes round again.
  const std::string text = "0123456789AB";  // 12 in a window of 8
  assert(Marquee(text, 8, milliseconds{0}) == "01234567");
  assert(Marquee(text, 8, milliseconds{1999}) == "01234567");
  assert(Marquee(text, 8, milliseconds{2000 + 300}) == "12345678");
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 9}) == "9AB   01");
  // A cycle is the hold and one step per character of text and gap (15).
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 12}) == "   01234");
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 14}) == " 0123456");
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 15}) == "01234567");
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 15 + 1999}) == "01234567");
  assert(Marquee(text, 8, milliseconds{2000 + 300 * 15 + 2300}) == "12345678");
  // Time before the start counts as the start.
  assert(Marquee(text, 8, milliseconds{-500}) == "01234567");
}

void TestRender() {
  MediaPanel panel;
  auto rows = panel.Render(std::nullopt, kStart);
  assert(rows[0] == "Nothing playing     ");
  assert(rows[1] == std::string(20, ' ') && rows[3] == std::string(20, ' '));

  NowPlaying song = Song();
  rows = panel.Render(song, kStart);
  // In the display's character set: ▶ and é are the CGROM's.
  assert(rows[0] == "\x10 Spotify  1:23/3:45");
  assert(rows[1] == "Halo                ");
  assert(rows[2] == "Beyonc\xA5             ");
  assert(rows[3] == "I Am... Sasha Fierce");
  rows = panel.Render(song, kStart + seconds{10});
  assert(rows[0] == "\x10 Spotify  1:33/3:45");

  song.state = PlaybackState::kPaused;
  assert(panel.Render(song, kStart)[0] == "\xFE\xFE Spotify 1:23/3:45");
  song.state = PlaybackState::kChanging;
  assert(panel.Render(song, kStart)[0] == ".. Spotify 1:23/3:45");
  song.state = PlaybackState::kStopped;
  song.position.reset();
  assert(panel.Render(song, kStart)[0] == "\xDC Spotify           ");

  // Without a length, only the position; a long player name is cut to fit.
  song = Song();
  song.app_id = "AVeryLongPlayerNameIndeed.exe";
  song.duration.reset();
  assert(panel.Render(song, kStart)[0] == "\x10 AVeryLongPlay 1:23");
  // An hour or longer: no room for both times.
  song = Song();
  song.position = milliseconds{3'723'000};
  song.duration = milliseconds{7'200'000};
  assert(panel.Render(song, kStart)[0] == "\x10 Spotify    1:02:03");
}

void TestScrollRestartsOnNewTrack() {
  MediaPanel panel;
  NowPlaying song = Song();
  song.title = "A Title Longer Than The Row";
  assert(panel.Render(song, kStart)[1] == "A Title Longer Than ");
  // Scrolled after the hold and a step.
  assert(panel.Render(song, kStart + milliseconds{2300})[1] ==
         " Title Longer Than T");
  // The position moving on doesn't restart it.
  song.position = milliseconds{90'000};
  assert(panel.Render(song, kStart + milliseconds{2600})[1] ==
         "Title Longer Than Th");
  // A new track does.
  song.title = "Another Title Longer Than The Row";
  assert(panel.Render(song, kStart + milliseconds{2900})[1] ==
         "Another Title Longer");
  // So does coming back after nothing played.
  panel.Render(std::nullopt, kStart + seconds{5});
  assert(panel.Render(song, kStart + seconds{6})[1] == "Another Title Longer");
}

void TestKeys() {
  const NowPlaying song = Song();
  auto press = [](Key key) { return KeyEvent{.key = key, .pressed = true}; };
  assert(MediaPanel::OnKey(press(Key::kEnter), song) == Command::kPlayPause);
  assert(MediaPanel::OnKey(press(Key::kUp), song) == Command::kPrevious);
  assert(MediaPanel::OnKey(press(Key::kDown), song) == Command::kNext);
  // Releases, other keys, and nothing playing: no command.
  assert(
      !MediaPanel::OnKey(KeyEvent{.key = Key::kEnter, .pressed = false}, song));
  assert(!MediaPanel::OnKey(press(Key::kExit), song));
  assert(!MediaPanel::OnKey(press(Key::kLeft), song));
  assert(!MediaPanel::OnKey(press(Key::kRight), song));
  assert(!MediaPanel::OnKey(press(Key::kEnter), std::nullopt));
  // Only what the player offers.
  NowPlaying limited = song;
  limited.can_play_pause = false;
  limited.can_next = false;
  limited.can_previous = false;
  assert(!MediaPanel::OnKey(press(Key::kEnter), limited));
  assert(!MediaPanel::OnKey(press(Key::kUp), limited));
  assert(!MediaPanel::OnKey(press(Key::kDown), limited));
}

}  // namespace

int main() {
  TestPlayerName();
  TestPositionAndTime();
  TestSummary();
  TestMarquee();
  TestRender();
  TestScrollRestartsOnNewTrack();
  TestKeys();
  return 0;
}
