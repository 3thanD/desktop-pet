local wezterm = require 'wezterm'
local config = wezterm.config_builder()

-- config.font_size = 20.0   (commented out: must be ignored)
config.font = wezterm.font_with_fallback { 'Fira Code', 'Segoe UI Emoji' }
config.font_size = 13.5
config.command_palette_font_size = 18.0
config.hide_tab_bar_if_only_one_tab = true
config.use_fancy_tab_bar = false
--[[
config.tab_bar_at_bottom = true
]]
config.window_frame = {
  font = wezterm.font { family = 'Roboto', weight = 'Bold' },
  font_size = 11.0,
}
config.window_padding = {
  left = 2,
  right = '2px',
  top = '0.25cell',
  bottom = 0,
}
return config
