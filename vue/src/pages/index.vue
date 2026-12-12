<script setup lang="ts">
import { useLocale } from '@/composables/useLocale';
import CameraView from '@/components/camera/CameraView.vue';
import PageHeader from '@/components/ui/PageHeader.vue';

const { $t } = useLocale();
</script>

<template>
  <div class="space-y-6 pb-10">
    <PageHeader :title="$t('home')" />
    <CameraView />
  </div>
</template>
