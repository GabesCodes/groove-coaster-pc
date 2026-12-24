/**
 * @file
 * The records page: what the player has reached on every chart, as the card keeps it.
 *
 * It only reads the card. Three views: numbers by difficulty, progress by level, and a list of charts.
 */
#pragma once
namespace pc {
/** Whether there are records to show: a player with a card, outside of a song. */
bool hasRecords();
/** Opens the page. Nothing happens without records. */
void openRecords();
}
