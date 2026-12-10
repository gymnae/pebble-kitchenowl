#pragma once
#include "app.h"

#define MAX_AMOUNTS 6
#define AMOUNT_LABEL_LEN 8

typedef struct {
  char label[AMOUNT_LABEL_LEN];
  char value[DESC_LEN];
} Amount;

// Amount suggestions for a description, the same ones the KitchenOwl app offers
// (ItemDescriptionParser.getSuggestions): fixed amounts for an empty description,
// otherwise steps added to the first number in it. Returns the number of suggestions.
int amounts_suggest(const char *desc, Amount out[MAX_AMOUNTS]);
