// Colour Help: the game's coins, goop and health meter in colours a colour-blind player can tell apart.
//
// Coins are tinted one by one as the stage makes them (SMS_EV_ITEM_SETUP, game->object_set_tint), and
// their HUD pictures drawn to match; the stage's burning and electric goop is drawn in a colour of its own
// (game->goop_kind_tint), FLUDD Weapons' goop too (it listens to "colour-help.goop"); the health meter's
// pieces are pictures of this mod's own (parts->hud_picture): full ones filled discs, lost ones hollow
// rings, so they are told apart by shape as well.
//
// The palettes were chosen by simulating each kind of colour blindness (Machado et al. 2009, full
// strength) and comparing the colours in CIE Lab: tools/check_palettes.py prints the distances.
#include "sms_mod.hpp"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include <vector>

namespace {

struct Palette {
	SmsColor red, blue, fire, electric, health; // 0: the game's own
};

// the colours to choose from in "My own colours" (0 the game's)
const SmsColor kColours[] = {0,          0xFFFFFFFF, 0x202020FF, 0x1E50FFFF, 0x48B8FFFF, 0xFF7800FF,
                             0xFFE000FF, 0xFF60C0FF, 0x10C040FF, 0xE01818FF, 0x003C46FF};
const char* const kColourNames[] = {"As the game has it", "White", "Black",  "Blue", "Light blue", "Orange",
                                    "Yellow",             "Pink",  "Green", "Red",  "Dark teal"};
const int kColourCount = (int)(sizeof kColours / sizeof kColours[0]);

const Palette kPalettes[] = {
    {0, 0, 0, 0, 0},                                                         // off
    {0xFFFFFFFF, 0x1E50FFFF, 0xFFE000FF, 0x48B8FFFF, 0xFFE000FF},            // protanopia
    {0xFFFFFFFF, 0x1E50FFFF, 0xFFE000FF, 0x48B8FFFF, 0xFFE000FF},            // deuteranopia
    {0xE01818FF, 0x003C46FF, 0xFF2020FF, 0x70F0FFFF, 0xFF4040FF},            // tritanopia
};
const int kModeOwn = 4;

// the HUD's panes: the health meter's nine pieces (the middle one, then the eight round it), full and lost
const int kPieces = 9;
void paneName(char out[5], int piece, bool lost)
{
	out[0] = 'l', out[1] = 'm', out[2] = (char)('0' + piece), out[3] = lost ? '2' : '1', out[4] = 0;
}

struct Picture {
	int kPic; // its side
	std::vector<uint8_t> px;
	explicit Picture(int side = 32) : kPic(side), px((size_t)side * side * 4, 0) {}
	// `c` over what is there, `a` 0..1
	void put(int x, int y, SmsColor c, float a)
	{
		if (a <= 0)
			return;
		uint8_t* p      = &px[((size_t)y * kPic + x) * 4];
		const float was = p[3] / 255.0f, out = a + was * (1 - a);
		for (int k = 0; k < 3; k++) {
			const float v = (float)((c >> (24 - 8 * k)) & 0xFF);
			p[k]          = (uint8_t)((v * a + p[k] * was * (1 - a)) / out + 0.5f);
		}
		p[3] = (uint8_t)(out * 255 + 0.5f);
	}
};

float edge(float d) { return d < -0.5f ? 1.0f : d > 0.5f ? 0.0f : 0.5f - d; } // inside where d < 0

SmsColor shaded(SmsColor c, float k)
{
	SmsColor out = c & 0xFF;
	for (int i = 0; i < 3; i++) {
		float v = (float)((c >> (24 - 8 * i)) & 0xFF) * k;
		out |= (SmsColor)(v > 255 ? 255 : v) << (24 - 8 * i);
	}
	return out;
}

// a disc (or, lost, a ring) with a dark rim and a white line inside it: seen on any background
Picture piecePicture(SmsColor c, bool lost)
{
	const int kPic = 32;
	Picture p(kPic);
	const float mid = (kPic - 1) * 0.5f, R = kPic * 0.46f;
	for (int y = 0; y < kPic; y++)
		for (int x = 0; x < kPic; x++) {
			const float dx = x - mid, dy = y - mid, d = sqrtf(dx * dx + dy * dy);
			if (lost) {
				p.put(x, y, 0x101010FF, edge(d - R) * edge(R * 0.62f - d) * 0.9f);
				p.put(x, y, 0xB0B0B0FF, edge(d - R * 0.92f) * edge(R * 0.72f - d));
				continue;
			}
			p.put(x, y, 0x101010FF, edge(d - R));
			p.put(x, y, 0xFFFFFFFF, edge(d - R * 0.88f));
			p.put(x, y, shaded(c, 1.05f - 0.25f * (dx + dy) / R), edge(d - R * 0.72f));
		}
	return p;
}

// a coin, face on, with its mark: a bar for red coins, a dot for blue ones
Picture coinPicture(SmsColor c, bool bar)
{
	const int kPic = 64;
	Picture p(kPic);
	const float mid = (kPic - 1) * 0.5f, W = kPic * 0.40f, H = kPic * 0.47f;
	for (int y = 0; y < kPic; y++)
		for (int x = 0; x < kPic; x++) {
			const float dx = x - mid, dy = y - mid;
			const float e = (sqrtf(dx * dx / (W * W) + dy * dy / (H * H)) - 1) * W; // about the distance outside it
			p.put(x, y, 0x101010FF, edge(e));
			p.put(x, y, shaded(c, 0.72f), edge(e + W * 0.12f));
			p.put(x, y, shaded(c, 1.05f - 0.2f * (dx + dy) / H), edge(e + W * 0.28f));
			const float m = bar ? fmaxf(fabsf(dx) - W * 0.14f, fabsf(dy) - H * 0.42f) : sqrtf(dx * dx + dy * dy) - W * 0.24f;
			p.put(x, y, 0x101010FF, edge(m - 2.5f));
			p.put(x, y, 0xFFFFFFFF, edge(m));
		}
	return p;
}

class ColourHelp : public sms::Mod {
public:
	using sms::Mod::Mod;

	struct Coin {
		SmsObject object;
		int kind;
	};
	std::vector<Coin> coins;
	Palette now      = {0, 0, 0, 0, 0};
	bool applied     = false; // `now` is what the HUD and the goop have
	uint32_t goopEvent = 0;

	bool canGoop() const { return game().size >= offsetof(SmsGameApi, goop_kind_tint) + sizeof(void*) && game().goop_kind_tint; }
	bool canTint() const { return game().size >= offsetof(SmsGameApi, object_set_tint) + sizeof(void*) && game().object_set_tint; }
	const SmsPartsApi* parts() const
	{
		return SMS_API_HAS(&api(), parts) && api().parts && api().parts->magic == SMS_PARTS_MAGIC &&
		               api().parts->size >= offsetof(SmsPartsApi, hud_picture) + sizeof(void*) && api().parts->hud_picture
		           ? api().parts
		           : nullptr;
	}

	SmsColor own(const char* key) const
	{
		const int i = setting(key, 0);
		return i > 0 && i < kColourCount ? kColours[i] : 0;
	}
	Palette wanted() const
	{
		const int mode = setting("mode", 0);
		Palette p      = {0, 0, 0, 0, 0};
		if (mode == kModeOwn) {
			p.red      = own("red_coins");
			p.blue     = own("blue_coins");
			p.fire     = own("fire_goop");
			p.electric = own("electric_goop");
			p.health   = own("health");
		} else if (mode > 0 && mode < kModeOwn)
			p = kPalettes[mode];
		if (!setting("coins", 1))
			p.red = p.blue = 0;
		if (!setting("goop", 1))
			p.fire = p.electric = 0;
		if (!setting("meter", 1))
			p.health = 0;
		return p;
	}

	void tint(const Coin& c) const
	{
		if (canTint())
			game().object_set_tint(c.object, c.kind == SMS_ITEM_RED_COIN ? now.red : now.blue);
	}

	void hud(const char* pane, const Picture* p) const
	{
		if (const SmsPartsApi* a = parts())
			a->hud_picture(pane, p ? p->px.data() : nullptr, p ? p->kPic : 0, p ? p->kPic : 0);
	}
	void coinHud(const char* pane, SmsColor c, bool bar) const
	{
		if (!c)
			return hud(pane, nullptr);
		const Picture p = coinPicture(c, bar);
		hud(pane, &p);
	}

	void apply(const Palette& p)
	{
		const Palette was = now;
		const bool all    = !applied;
		now               = p;
		applied           = true;
		if (all || was.red != p.red || was.blue != p.blue)
			for (size_t i = 0; i < coins.size(); i++)
				tint(coins[i]);
		// (nothing taken back that was never given: another mod may have pictures there)
		if (was.red != p.red)
			coinHud("r_ic", p.red, true);
		if (was.blue != p.blue)
			coinHud("d_ic", p.blue, false);
		if (was.health != p.health) {
			Picture full, lost;
			if (p.health)
				full = piecePicture(p.health, false), lost = piecePicture(p.health, true);
			for (int i = 0; i < kPieces; i++) {
				char pane[5];
				paneName(pane, i, false);
				hud(pane, p.health ? &full : nullptr);
				paneName(pane, i, true);
				hud(pane, p.health ? &lost : nullptr);
			}
		}
		if (canGoop() && (was.fire != p.fire || was.electric != p.electric)) {
			// (not quite all of the colour: the goop's own look stays under it)
			game().goop_kind_tint(SMS_GOOP_KIND_FIRE, p.fire ? (p.fire & 0xFFFFFF00u) | 0xE8 : 0);
			game().goop_kind_tint(SMS_GOOP_KIND_ELECTRIC, p.electric ? (p.electric & 0xFFFFFF00u) | 0xE8 : 0);
		}
	}

	// FLUDD Weapons' goop: told each second, so it hears it whichever mod loads first, and goes back to its
	// own a while after this mod is gone
	void tell()
	{
		if (!goopEvent)
			return;
		uint32_t data[2] = {now.fire, now.electric};
		core().emit(handle(), goopEvent, data, sizeof data);
	}

	int load() override
	{
		const char* const kModes[] = {"Off", "Protanopia (red looks dark)", "Deuteranopia (red and green alike)",
		                              "Tritanopia (blue and green alike)", "My own colours (below)"};
		optionChoice("mode", "Colour blindness", std::vector<const char*>(kModes, kModes + 5), 0);
		optionBool("coins", "Recolour red and blue coins", true);
		optionBool("goop", "Recolour burning and electric goop", true);
		optionBool("meter", "Recolour the health meter, lost health as rings", true);
		const std::vector<const char*> names(kColourNames, kColourNames + kColourCount);
		optionChoice("red_coins", "My own colours, red coins", names, 0);
		optionChoice("blue_coins", "My own colours, blue coins", names, 0);
		optionChoice("fire_goop", "My own colours, burning goop", names, 0);
		optionChoice("electric_goop", "My own colours, electric goop", names, 0);
		optionChoice("health", "My own colours, health meter", names, 0);
		if (!canGoop())
			info("this game cannot recolour goop by its kind: goop keeps its colours (update the game)");
		goopEvent = core().event_id ? core().event_id("colour-help.goop") : 0;

		// (the stage's coins are set up as it loads: the last stage's are gone by the first of them)
		on(SMS_EV_STAGE_LEAVING, [this](SmsEvent&) { coins.clear(); });
		on<SmsEvItemSetup>(SMS_EV_ITEM_SETUP, [this](SmsEvItemSetup& e) {
			if (e.kind != SMS_ITEM_RED_COIN && e.kind != SMS_ITEM_BLUE_COIN)
				return;
			for (size_t i = 0; i < coins.size(); i++)
				if (coins[i].object == e.object) { // made where one of the last stage's was
					coins.erase(coins.begin() + i);
					break;
				}
			const Coin c = {e.object, e.kind};
			coins.push_back(c);
			if (!applied)
				apply(wanted());
			if (e.kind == SMS_ITEM_RED_COIN ? now.red : now.blue)
				tint(c);
		});
		on(SMS_EV_TICK, [this](SmsEvent&) {
			if (++ticks % 15)
				return;
			const Palette p = wanted();
			if (!applied || memcmp(&p, &now, sizeof p) != 0)
				apply(p);
			if (ticks % 30 == 0)
				tell();
		});
		return 0;
	}
	uint32_t ticks = 0;

	~ColourHelp() override
	{
		const Palette none = {0, 0, 0, 0, 0};
		if (applied)
			apply(none);
	}
};

} // namespace

SMS_MOD_CLASS(ColourHelp)
