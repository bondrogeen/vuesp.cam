<script setup lang="ts">
import { computed } from 'vue';
import { StorageCard } from 'vuesp-components/storage';

import { createFsAdapter } from '@/composables/storage/fsAdapter';
import { createSdAdapter } from '@/composables/storage/sdAdapter';
import { useStorageBrowser } from '@/composables/storage/useStorageBrowser';
import { useLocale } from '@/composables/useLocale';

const { getLocale } = useLocale();

const fs = useStorageBrowser(createFsAdapter());
const sd = useStorageBrowser(createSdAdapter());

const locale = computed(() => (getLocale() === 'en' ? 'en' : 'ru'));
</script>

<template>
  <div class="grid grid-cols-1 gap-4 xl:grid-cols-2">
    <StorageCard :browser="fs" :locale="locale" />
    <StorageCard :browser="sd" :locale="locale" />
  </div>
</template>
