# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# Render reproducible static comparison charts with the R base graphics device.
arguments <- commandArgs(trailingOnly = TRUE)
if (length(arguments) != 2L) {
  stop("usage: Rscript plots.R SUMMARY_CSV OUTPUT_DIRECTORY")
}
observations <- read.csv(arguments[1], na.strings = "", check.names = FALSE)
output <- arguments[2]
series <- observations[observations$mode == "durable" & observations$layout == "single", ]
if (!nrow(series)) {
  stop("no durable single-table observations")
}
width <- max(series$columns)
series <- series[series$columns == width, ]
engine_names <- c("V3 delta", "V3 consolidato", "Riferimento SQL")
engine_fields <- paste0(c("delta", "consolidated", "reference"), "_median")
colors <- c("#007167", "#354BCB", "#AD5514")
shapes <- c(16, 17, 15)
text_dark <- "#182A3A"
text_light <- "#425367"
grid <- "#DFE6EF"
axis_light <- "#ABBACB"
plot_rows <- sort(unique(series$rows))
row_label <- function(value) {
  ifelse(value >= 1000000, paste0(value / 1000000, "M"), paste0(value / 1000, "k"))
}

open_plot <- function(file, height) {
  device <- if (capabilities("cairo")) "cairo" else "quartz"
  png(filename = file.path(output, file), width = 1680, height = height, res = 144,
      type = device, bg = "#FFFFFF")
}

plot_card <- function(operation, metric, divisor, title, unit_label) {
  selected <- series[series$operation == operation & series$metric == metric, ]
  ordered <- selected[match(plot_rows, selected$rows), engine_fields, drop = FALSE]
  draw_values <- as.matrix(ordered) / divisor
  draw_values[!is.finite(draw_values) | draw_values <= 0] <- NA_real_
  valid <- draw_values[!is.na(draw_values)]
  if (!length(valid)) {
    plot.new()
    title(main = title)
    text(0.5, 0.5, "Misura assente", col = text_light)
    return(invisible(NULL))
  }
  limits <- c(min(valid) * 0.77, max(valid) * 1.28)
  ticks <- grDevices::axisTicks(log10(limits), log = TRUE, nint = 4L)
  ticks <- ticks[ticks >= limits[1] & ticks <= limits[2]]
  if (!length(ticks)) {
    ticks <- pretty(valid, n = 3)
    ticks <- ticks[ticks > limits[1] & ticks < limits[2]]
  }
  plot(plot_rows, rep(NA_real_, length(plot_rows)), type = "n", log = "xy",
       ylim = limits, axes = FALSE, xlab = "", ylab = unit_label, main = title)
  abline(h = ticks, col = grid, lwd = 1)
  abline(v = plot_rows, col = grid, lwd = 0.8)
  axis(1, at = plot_rows, labels = row_label(plot_rows), col = axis_light, col.axis = text_light)
  axis(2, at = ticks, labels = format(ticks, trim = TRUE, scientific = FALSE, decimal.mark = ","),
       las = 1, col = axis_light, col.axis = text_light)
  box(bty = "l", col = axis_light)
  for (engine in seq_along(engine_fields)) {
    lines(plot_rows, draw_values[, engine], type = "b", pch = shapes[engine], lwd = 2,
          col = colors[engine], cex = 0.75)
  }
}

add_header <- function(title) {
  mtext(title, side = 3, outer = TRUE, line = 2.8, adj = 0.03, cex = 1.45,
        col = text_dark, font = 2)
  mtext(sprintf("%d colonne · tabella singola su file · mediane native Release · asse orizzontale in righe", width),
        side = 3, outer = TRUE, line = 1.15, adj = 0.03, cex = 0.97, col = text_light)
}

add_legend <- function() {
  par(oma = rep(0, 4), fig = c(0, 1, 0, 1), mar = rep(0, 4), new = TRUE)
  plot.new()
  plot.window(c(0, 1), c(0, 1), xaxs = "i", yaxs = "i")
  legend(0.5, 0.034, legend = engine_names, xjust = 0.5, yjust = 0.5,
         horiz = TRUE, bty = "n", col = colors, pch = shapes, lwd = 2,
         cex = 0.92, text.col = text_dark, seg.len = 2.5, x.intersp = 0.8)
}

open_plot("latenza.png", 1160)
par(mfrow = c(3, 2), mar = c(2.4, 5.3, 2, 1.1), oma = c(3.2, 0.4, 5.0, 0.4),
    col.main = text_dark, col.lab = text_light, cex.main = 1.18, mgp = c(2.9, 0.6, 0))
plot_card("count", "warm", 1000000, "COUNT(*)", "ms")
plot_card("filtered_sum", "warm", 1000000, "SUM filtrato", "ms")
plot_card("grouped_count", "warm", 1000000, "COUNT per gruppo", "ms")
plot_card("point", "warm", 1000000, "Ricerca per chiave primaria", "ms")
plot_card("wide_page", "warm", 1000000, "Intervallo ordinato di 128 righe", "ms")
plot_card("equi_join", "warm", 1000000, "Self-join su 16 chiavi", "ms")
add_header("Latenza delle query a caldo")
add_legend()
invisible(dev.off())

open_plot("memoria.png", 620)
par(mfrow = c(1, 2), mar = c(2.7, 5.3, 2.0, 1.1), oma = c(3.1, 0.4, 5.0, 0.4),
    col.main = text_dark, col.lab = text_light, cex.main = 1.12, mgp = c(2.9, 0.6, 0))
plot_card("process", "rss_peak", 1024^2, "Picco dell'intero processo", "MiB")
plot_card("reopen", "rss", 1024^2, "RSS istantaneo alla riapertura", "MiB")
add_header("Memoria residente del processo")
add_legend()
invisible(dev.off())
